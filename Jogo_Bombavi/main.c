//o estado do jogo é compartilhado entre a thread do jogo e a gráfica pelo mutex
//a thread gráfica desenha logo depois de cada quadro de lógica, assim a reação a uma tecla vai para o vga na vsync
//seguinte, sem esperar uma volta inteira do laço gráfico (menos latência)

//o desempenho ups, fps e latência das teclas no terminal e no canto inferior esquerdo da tela, resumo ao sair
//só a thread gráfica fala com o hardware, sempre pela api do driver (coproc_driver.h)
#define _POSIX_C_SOURCE 200809L
#include "coproc_driver.h" //api do driver em assembly (única porta para o coprocessador)
#include "game.h"
#include "input.h" //o teclado é compartilhado pelo mutex interno de input_usb.c
#include "perf.h"

//thread_entrada: lê o teclado usb o tempo todo
//thread_jogo: roda a lógica a GAME_FPS (30) quadros/s: estados, regras, tempo
//thread_grafica: envia ao coprocessador só o que mudou e faz o SWAP_FB (vsync)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <time.h>

static volatile int running_flag = 1; //1 = jogo rodando
//lido/escrito por várias threads (e pelo ctrl+c): acesso atômico
//__sync_* existe desde o gcc 4.1 (o gcc da placa não tem __atomic_*)
#define running (__sync_fetch_and_or(&running_flag, 0)) //lê sem alterar
#define PARAR() ((void)__sync_fetch_and_and(&running_flag, 0)) //zera a flag
static pthread_mutex_t jogo_mtx = PTHREAD_MUTEX_INITIALIZER; //protege o estado do jogo
static pthread_cond_t novo_quadro = PTHREAD_COND_INITIALIZER; //lógica -> gráfica

//explica no terminal um erro do driver (só a primeira vez: o driver guarda o erro)
static void erro_driver(int r)
{
    static int avisado; //1 = já explicou
    if (avisado)
        return;
    avisado = 1;
    switch (r) {
    case COPROC_ERR_FIFO_CHEIA:
        fprintf(stderr, "[coproc] FIFO cheia (modo fila ligado?)\n");
        break;
    case COPROC_ERR_TIMEOUT:
        fprintf(stderr, "[coproc] timeout: instrução não terminou\n");
        break;
    case COPROC_ERR_HALT:
        fprintf(stderr, "[coproc] coprocessador em HALT — use coproc_reset\n");
        break;
    case COPROC_ERR_NAO_INIT:
        fprintf(stderr, "[coproc] driver não iniciado\n");
        break;
    case COPROC_ERR_INVALIDO:
        fprintf(stderr, "[coproc] parâmetro inválido\n");
        break;
    default:
        fprintf(stderr, "[coproc] erro desconhecido %d\n", r);
    }
}

//imprime o status do coprocessador no terminal
static void print_status(const char *tag)
{
    int st = coproc_status();
    unsigned s = (st < 0) ? 0u : (unsigned)st; //erro = 0
    printf("%s STATUS=0x%02X [", tag ? tag : "", s);
    if (s & COPROC_ST_BUSY) printf("BUSY ");
    if (s & COPROC_ST_MODO_FILA) printf("FILA ");
    if (s & COPROC_ST_FIFO_FULL) printf("FULL ");
    if (s & COPROC_ST_FIFO_EMPTY) printf("EMPTY ");
    if (s & COPROC_ST_VSYNC) printf("VSYNC ");
    if (s & COPROC_ST_HALT) printf("HALT ");
    printf("BG=%c FB=%c]\n",
           (s & COPROC_ST_BG_FRENTE) ? 'B' : 'A',
           (s & COPROC_ST_FB_FRENTE) ? 'B' : 'A');
}

//ctrl+c ou kill: pede para todas as threads pararem
static void on_signal(int sig)
{
    (void)sig;
    PARAR();
}

//thread 1: entradas do teclado
static void *thread_entrada(void *arg)
{
    (void)arg;
    while (running)
        input_pump(10); //espera eventos por até 10 ms
    return NULL;
}

//thread 2: o jogo em si (ritmo fixo de GAME_FPS)
static void *thread_jogo(void *arg)
{
    (void)arg;
    const long periodo_ns = 1000000000L / GAME_FPS; //duração de um quadro em ns
    struct timespec prox; //instante do próximo quadro
    clock_gettime(CLOCK_MONOTONIC, &prox);

    while (running) {
        pthread_mutex_lock(&jogo_mtx);
        perf_tick_begin();
        game_update();
        perf_tick_end();
        int sair = game_quit();
        pthread_cond_signal(&novo_quadro); //acorda a thread gráfica
        pthread_mutex_unlock(&jogo_mtx);
        perf_report(); //1 linha por segundo
        if (sair) { PARAR(); break; }

        //agenda o próximo quadro em tempo absoluto (não acumula atraso)
        prox.tv_nsec += periodo_ns;
        while (prox.tv_nsec >= 1000000000L) { prox.tv_nsec -= 1000000000L; prox.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &prox, NULL);
    }
    return NULL;
}

//thread 3: envio da parte gráfica
static void *thread_grafica(void *arg)
{
    (void)arg;
    uint32_t desenhado = (uint32_t)-1; //último quadro de lógica desenhado
    while (running) {
        pthread_mutex_lock(&jogo_mtx);
        //espera um quadro de lógica novo (no máx. 50 ms, para nunca travar)
        if (perf_tick_id() == desenhado) {
            struct timespec ate;
            clock_gettime(CLOCK_REALTIME, &ate);
            ate.tv_nsec += 50000000L;
            if (ate.tv_nsec >= 1000000000L) { ate.tv_nsec -= 1000000000L; ate.tv_sec++; }
            pthread_cond_timedwait(&novo_quadro, &jogo_mtx, &ate);
        }
        desenhado = perf_tick_id(); //quadro de lógica que está sendo desenhado
        game_draw(); //tiles e sprites que mudaram
        pthread_mutex_unlock(&jogo_mtx);
        int r = coproc_quadro_fim(); //SWAP_FB: espera a vsync (fora do mutex)
        if (r < 0)
            erro_driver(r); //coprocessador parou de responder
        perf_frame_shown(desenhado); //fecha a medição entrada -> tela
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    printf("========================================\n");
    printf("  BOM BAVI — HPS + Coprocessador grafico\n");
    printf("========================================\n");

    signal(SIGINT, on_signal); //ctrl+c
    signal(SIGTERM, on_signal); //kill

    int r = coproc_init(); //abre o driver, confere o .sof e limpa o coprocessador
    if (r < 0) {
        if (r == COPROC_ERR_HW)
            fprintf(stderr,
                "[coproc] O .sof gravado não reconhece CTRL (opcode 62).\n"
                "Compile o projeto atualizado no Quartus e grave o novo .sof.\n");
        else
            fprintf(stderr, "[coproc] coproc_init falhou (%d): %s%s\n", r, strerror(-r),
                    (r == -13 || r == -1) ? " — rode com sudo" : "");
        return 1;
    }
    printf("[coproc] Coprocessador pronto\n");

    if (input_init() < 0) { //abre o teclado
        fprintf(stderr, "Falha ao iniciar o teclado (/dev/input)\n");
        coproc_close();
        return 1;
    }

    print_status("Inicial");
    perf_init();
    game_set_seed((unsigned)time(NULL)); //mapa diferente a cada execução
    game_start_menu(); //estado ABERTURA

    pthread_t t_in, t_jogo, t_gfx;
    if (pthread_create(&t_in, NULL, thread_entrada, NULL) ||
        pthread_create(&t_jogo, NULL, thread_jogo, NULL) ||
        pthread_create(&t_gfx, NULL, thread_grafica, NULL)) {
        fprintf(stderr, "Falha ao criar as threads\n");
        PARAR();
        coproc_close();
        return 1;
    }

    printf("Rodando... (sair: opcao SAIR no menu, ou Ctrl+C)\n");

    pthread_join(t_jogo, NULL); //espera o jogo terminar
    PARAR();
    pthread_mutex_lock(&jogo_mtx);
    pthread_cond_broadcast(&novo_quadro); //acorda a thread gráfica para ela sair
    pthread_mutex_unlock(&jogo_mtx);
    pthread_join(t_gfx, NULL);
    pthread_join(t_in, NULL);

    printf("\nEncerrando...\n");
    perf_summary();
    coproc_reset(1); //limpa a tela (reset total + estado padrão)
    print_status("Final");
    coproc_close();
    input_close();
    return 0;
}