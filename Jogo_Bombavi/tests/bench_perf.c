//bench_perf.c: mede ups, fps e latência no pc com as mesmas 3 threads do jogo
//
//make bench: vsync simulada a 60 hz e a 30 hz, 10 s cada
//./bench_perf 30 15: vsync simulada a 30 hz (pior caso), 15 s
//
//usa o main.c de verdade (threads, mutex, sincronia lógica -> gráfica) e o
//input_usb.c de verdade; só o coprocessador é falso: cada instrução custa
//~2 µs e o SWAP_FB (coproc_quadro_fim) espera a próxima vsync, como no fpga
//um "robô" aperta teclas em instantes aleatórios (como um teclado) e o
//perf.c mede entrada -> lógica -> tela, sai com código 0 se os requisitos
//(>= 30 atualizações/s e <= 100 ms) forem atendidos
#define main jogo_main //renomeia o main do jogo para usar só as threads
#include "../main.c"
#undef main

#include "../input_usb.h"
#include <linux/input.h>
#include <stdlib.h>

//coprocessador falso

static uint64_t vs_period; //período da vsync em ns

//espera ocupada de ns nanossegundos (simula o tempo de uma instrução)
static void spin_ns(uint64_t ns)
{
    uint64_t t = perf_now_ns() + ns;
    while (perf_now_ns() < t) { }
}

int coproc_init(void) { return 0; }
void coproc_close(void) { }
int coproc_status(void) { return 0; }
int coproc_reset(int t) { (void)t; return 0; }
//SWAP_FB: espera a próxima vsync
int coproc_quadro_fim(void)
{
    uint64_t now = perf_now_ns();
    uint64_t next = (now / vs_period + 1) * vs_period;
    struct timespec ts = {(time_t)(next / 1000000000ull), (long)(next % 1000000000ull)};
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL);
    return 0;
}
//funções de desenho que o jogo usa: n instruções de ~2 µs cada
int coproc_bg_tile(int a, int l, int c, int t) { (void)a; (void)l; (void)c; (void)t; spin_ns(2000); return 0; }
int coproc_spr_pos(int k, int x, int y) { (void)k; (void)x; (void)y; spin_ns(2000); return 0; }
int coproc_spr_padrao(int k, int p) { (void)k; (void)p; spin_ns(2000); return 0; }
int coproc_spr_cfg(int k, int fh, int fv, int pri) { (void)k; (void)fh; (void)fv; (void)pri; spin_ns(2000); return 0; }
int coproc_spr_esconde(int k) { (void)k; spin_ns(2000); return 0; }
int coproc_spr_mostra(int k, int x, int y, int p, int pri) { (void)k; (void)x; (void)y; (void)p; (void)pri; spin_ns(6000); return 0; }
int coproc_poly_desenha(int s, int t, int x, int y, int sz, int cor) { (void)s; (void)t; (void)x; (void)y; (void)sz; (void)cor; spin_ns(6000); return 0; }
int coproc_poly_esconde(int s) { (void)s; spin_ns(2000); return 0; }

//robô que aperta teclas

//aperta a tecla, segura hold_ms e solta
static void tap(uint32_t code, int hold_ms)
{
    input_usb_key(code, 1);
    struct timespec ts = {0, hold_ms * 1000000L};
    nanosleep(&ts, NULL);
    input_usb_key(code, 0);
}

int main(int argc, char **argv)
{
    int hz = argc > 1 ? atoi(argv[1]) : 60; //frequência da vsync simulada
    int secs = argc > 2 ? atoi(argv[2]) : 15; //duração do teste
    vs_period = 1000000000ull / (uint64_t)(hz > 0 ? hz : 60);
    printf("== bench: VSYNC simulada %d Hz, %d s, logica a %d Hz ==\n", hz, secs, GAME_FPS);

    coproc_init();
    perf_init();
    game_set_seed(1234);
    game_start_menu();

    pthread_t t_jogo, t_gfx;
    pthread_create(&t_jogo, NULL, thread_jogo, NULL);
    pthread_create(&t_gfx, NULL, thread_grafica, NULL);

    tap(KEY_ENTER, 40); //abertura -> menu
    struct timespec pausa = {0, 300000000L};
    nanosleep(&pausa, NULL);
    tap(KEY_ENTER, 40); //JOGAR

    static const uint32_t keys[] = {KEY_W, KEY_A, KEY_S, KEY_D, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_B, KEY_V};
    srand(99);
    uint64_t end = perf_now_ns() + (uint64_t)secs * 1000000000ull;
    while (perf_now_ns() < end && running) {
        long wait_ms = 60 + rand() % 240; //intervalo aleatório (fase qualquer)
        struct timespec w = {0, wait_ms * 1000000L + (rand() % 1000) * 1000L};
        nanosleep(&w, NULL);
        tap(keys[rand() % (int)(sizeof keys / sizeof keys[0])], 30 + rand() % 50);
    }

    //encerra as threads como o main.c
    PARAR();
    pthread_mutex_lock(&jogo_mtx);
    pthread_cond_broadcast(&novo_quadro);
    pthread_mutex_unlock(&jogo_mtx);
    pthread_join(t_jogo, NULL);
    pthread_join(t_gfx, NULL);
    return perf_summary();
}
