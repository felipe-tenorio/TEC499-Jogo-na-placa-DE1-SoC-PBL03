//teclado usb via api nativa do linux linux/input.h
//roda em duas threads: input_usb_read() como entrada e input_usb_poll() como o jogo, com as teclas protegidas por key_mtx

#define _POSIX_C_SOURCE 200809L
#include "input_usb.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/ioctl.h>
#include <poll.h>
#include <time.h>
#include <pthread.h>
#include <linux/input.h> //nativa do linux
#include "perf.h"

//teclas compartilhadas entre a thread de entrada e a thread do jogo
static pthread_mutex_t key_mtx = PTHREAD_MUTEX_INITIALIZER;

//ações do jogo (um bit para cada)
enum {
    K_P1_LEFT = 1u << 0, K_P1_RIGHT = 1u << 1, K_P1_UP = 1u << 2, K_P1_DOWN = 1u << 3, //movimento do jogador 1
    K_P2_LEFT = 1u << 4, K_P2_RIGHT = 1u << 5, K_P2_UP = 1u << 6, K_P2_DOWN = 1u << 7, //movimento do jogador 2
    K_P1_BOMB = 1u << 8, K_P2_BOMB = 1u << 9, //bombas
    K_PAUSE = 1u << 11, //pause
    K_P1_KICK = 1u << 12, K_P2_KICK = 1u << 13 //chutes
};
#define P1_AXIS_X (K_P1_LEFT | K_P1_RIGHT) //eixo horizontal do jogador 1
#define P1_AXIS_Y (K_P1_UP | K_P1_DOWN) //eixo vertical do jogador 1
#define P2_AXIS_X (K_P2_LEFT | K_P2_RIGHT) //eixo horizontal do jogador 2
#define P2_AXIS_Y (K_P2_UP | K_P2_DOWN) //eixo vertical do jogador 2

//mapeamento: código linux KEY_* -> ação do jogo
//(valores oficiais de linux/input-event-codes.h)
static const struct { uint16_t code; unsigned key; } KEYMAP[] = {
    {KEY_A, K_P1_LEFT},
    {KEY_D, K_P1_RIGHT},
    {KEY_W, K_P1_UP},
    {KEY_S, K_P1_DOWN},
    {KEY_B, K_P1_BOMB},
    {KEY_LEFT, K_P2_LEFT},
    {KEY_RIGHT, K_P2_RIGHT},
    {KEY_UP, K_P2_UP},
    {KEY_DOWN, K_P2_DOWN},
    {KEY_ENTER, K_P2_BOMB},
    {KEY_KPENTER, K_P2_BOMB}, //enter do teclado numérico
    {KEY_V, K_P1_KICK}, //ba chuta a bola (poder "chute")
    {KEY_RIGHTSHIFT, K_P2_KICK}, //vi chuta a bola
    {KEY_LEFTSHIFT, K_P2_KICK},
    {KEY_P, K_PAUSE},
    //(sem tecla de sair: use SAIR no menu inicial, ou ctrl+c)
};
#define KEYMAP_LEN ((int)(sizeof KEYMAP / sizeof KEYMAP[0])) //quantidade de teclas mapeadas

#define MOVE_FRAMES 2 //tecla segurada = 1 passo a cada N frames
#define MAX_DEVS 8 //quantos event* podemos abrir ao mesmo tempo

static unsigned held; //teclas seguradas agora
static unsigned pressed; //teclas apertadas desde o último quadro
static int prefer_x[2]; //1 = na diagonal vale o eixo x (última tecla apertada)
static unsigned tick; //contador para o passo da tecla segurada
static int debug; //1 = imprime cada tecla (variável JOGO_USB_DEBUG)

//parte sem hardware

void input_usb_key(uint32_t keycode, int is_pressed)
{
    input_usb_key_at(keycode, is_pressed, 0);
}

//t_ns = instante do evento (relógio monotônico do kernel); 0 = agora
void input_usb_key_at(uint32_t keycode, int is_pressed, uint64_t t_ns)
{
    unsigned bit = 0; //ação da tecla (0 = tecla não usada)
    for (int k = 0; k < KEYMAP_LEN; k++) {
        if (KEYMAP[k].code == keycode) {
            bit = KEYMAP[k].key;
            break;
        }
    }
    if (!bit)
        return;

    if (debug)
        printf("[input] KEY_%u %s\n", keycode, is_pressed ? "press" : "release");

    pthread_mutex_lock(&key_mtx);
    if (is_pressed) {
        if (!(held & bit)) { //só conta a primeira vez (não a repetição)
            pressed |= bit;
            perf_key_event(t_ns); //começa a medir a latência desta tecla
        }
        held |= bit;

        //a última tecla apertada decide o eixo quando há duas direções
        if (bit & P1_AXIS_X) prefer_x[0] = 1;
        else if (bit & P1_AXIS_Y) prefer_x[0] = 0;
        if (bit & P2_AXIS_X) prefer_x[1] = 1;
        else if (bit & P2_AXIS_Y) prefer_x[1] = 0;
    } else {
        held &= ~bit; //soltou a tecla
    }
    pthread_mutex_unlock(&key_mtx);
}

//converte as teclas de um jogador em dx/dy (-1, 0, 1), sem diagonal
static void direction(unsigned move, unsigned left, unsigned right,
                      unsigned up, unsigned down, int pref_x, int *dx, int *dy)
{
    int x = !!(move & right) - !!(move & left);
    int y = !!(move & down) - !!(move & up);

    if (x && y) { //diagonal: fica só um eixo
        if (pref_x) y = 0;
        else x = 0;
    }
    if (x) *dx = x;
    if (y) *dy = y;
}

void input_usb_apply(Input *in)
{
    pthread_mutex_lock(&key_mtx);
    if (pressed)
        perf_key_consumed(); //entrada -> lógica
    unsigned move = pressed; //tecla nova sempre anda

    if (++tick >= MOVE_FRAMES) { //tecla segurada anda a cada MOVE_FRAMES
        tick = 0;
        move |= held;
    }

    direction(move, K_P1_LEFT, K_P1_RIGHT, K_P1_UP, K_P1_DOWN,
              prefer_x[0], &in->dx1, &in->dy1);
    direction(move, K_P2_LEFT, K_P2_RIGHT, K_P2_UP, K_P2_DOWN,
              prefer_x[1], &in->dx2, &in->dy2);

    //ações de um toque só valem quando a tecla é apertada
    if (pressed & K_P1_BOMB) in->bomb1 = 1;
    if (pressed & K_P2_BOMB) in->bomb2 = 1;
    if (pressed & K_P1_KICK) in->kick1 = 1;
    if (pressed & K_P2_KICK) in->kick2 = 1;
    if (pressed & K_PAUSE) in->pause = 1;

    pressed = 0; //já foram consumidas
    pthread_mutex_unlock(&key_mtx);
}

void input_usb_clear(void)
{
    pthread_mutex_lock(&key_mtx);
    held = pressed = 0;
    tick = 0;
    pthread_mutex_unlock(&key_mtx);
}

//parte com /dev/input/event* (linux/input.h)

static int fds[MAX_DEVS]; //descritores dos teclados abertos
static int mono_ok[MAX_DEVS]; //1 = ev.time vem em CLOCK_MONOTONIC
static int n_fds; //quantos teclados abertos
static int rescan_ms; //tempo desde a última procura por teclado
static int warned; //1 = aviso já impresso

//verifica se o device tem teclas (EV_KEY) e pelo menos algumas letras
static int is_keyboard(int fd)
{
    unsigned long evbit[EV_MAX / (sizeof(long) * 8) + 1]; //tipos de evento suportados
    unsigned long keybit[KEY_MAX / (sizeof(long) * 8) + 1]; //teclas suportadas

    memset(evbit, 0, sizeof evbit);
    memset(keybit, 0, sizeof keybit);

    if (ioctl(fd, EVIOCGBIT(0, sizeof evbit), evbit) < 0)
        return 0;
    if (!(evbit[EV_KEY / (sizeof(long) * 8)] & (1UL << (EV_KEY % (sizeof(long) * 8))))) //sem teclas
        return 0;

    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keybit), keybit) < 0)
        return 0;

    //aceita se tiver pelo menos A, W, S, D ou setas
    static const int need[] = {KEY_A, KEY_W, KEY_S, KEY_D, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN};
    for (size_t i = 0; i < sizeof need / sizeof need[0]; i++) {
        int k = need[i];
        if (keybit[k / (sizeof(long) * 8)] & (1UL << (k % (sizeof(long) * 8))))
            return 1;
    }
    return 0;
}

//fecha todos os teclados abertos
static void close_all(void)
{
    for (int i = 0; i < n_fds; i++) {
        if (fds[i] >= 0)
            close(fds[i]);
        fds[i] = -1;
    }
    n_fds = 0;
}

//procura e abre todos os teclados em /dev/input, devolve quantos abriu
static int open_keyboards(void)
{
    DIR *dir = opendir("/dev/input");
    if (!dir) {
        if (!warned) {
            printf("[input] nao consegui abrir /dev/input: %s\n"
                   "        (rode com sudo ou coloque o usuario no grupo 'input')\n",
                   strerror(errno));
            warned = 1;
        }
        return 0;
    }

    close_all();

    struct dirent *de;
    while ((de = readdir(dir)) != NULL && n_fds < MAX_DEVS) {
        if (strncmp(de->d_name, "event", 5) != 0) //só arquivos event*
            continue;

        char path[300];
        snprintf(path, sizeof path, "/dev/input/%s", de->d_name);

        int fd = open(path, O_RDONLY | O_NONBLOCK);
#ifdef EVIOCSCLOCKID
        if (fd >= 0) { //carimbo dos eventos no relógio monotônico (perf)
            int clk = CLOCK_MONOTONIC;
            mono_ok[n_fds < MAX_DEVS ? n_fds : 0] = ioctl(fd, EVIOCSCLOCKID, &clk) == 0;
        }
#endif
        if (fd < 0)
            continue;

        if (!is_keyboard(fd)) { //mouse, botões etc.
            close(fd);
            continue;
        }

        //nome amigável (opcional)
        char name[128] = "(desconhecido)";
        ioctl(fd, EVIOCGNAME(sizeof name), name);

        fds[n_fds++] = fd;
        printf("Teclado aberto: %s (%s)\n", path, name);
    }
    closedir(dir);

    if (n_fds == 0 && !warned) {
        printf("[input] nenhum teclado encontrado em /dev/input/event*\n"
               "        conecte o teclado na USB-A e aguarde (rescan automatico)\n");
        warned = 1;
    }
    if (n_fds > 0)
        warned = 0;

    return n_fds;
}

int input_usb_init(void)
{
    debug = getenv("JOGO_USB_DEBUG") != NULL;
    for (int i = 0; i < MAX_DEVS; i++)
        fds[i] = -1;
    n_fds = 0;
    rescan_ms = 0;
    warned = 0;
    input_usb_clear();

    open_keyboards();
    return 0; //sempre "ok": mesmo sem teclado o jogo sobe e tenta de novo
}

void input_usb_close(void)
{
    close_all();
    input_usb_clear();
}

//thread de entrada, espera até timeout_ms por eventos (poll) e os aplica
void input_usb_read(int timeout_ms)
{
    struct pollfd pfd[MAX_DEVS];
    int map[MAX_DEVS], n = 0; //map: posição em pfd -> índice em fds

    for (int i = 0; i < n_fds; i++)
        if (fds[i] >= 0) { pfd[n].fd = fds[i]; pfd[n].events = POLLIN; map[n++] = i; }

    if (n == 0) { //sem teclado: só espera
        struct timespec ts = {timeout_ms / 1000, (long)(timeout_ms % 1000) * 1000000L};
        nanosleep(&ts, NULL);
    } else if (poll(pfd, (nfds_t)n, timeout_ms) > 0) {
        for (int k = 0; k < n; k++) {
            int i = map[k];
            if (!(pfd[k].revents & (POLLIN | POLLERR | POLLHUP)))
                continue;
            struct input_event ev;
            for (;;) { //lê todos os eventos pendentes
                ssize_t r = read(fds[i], &ev, sizeof ev);
                if (r < 0) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) //acabaram os eventos
                        break;
                    close(fds[i]); //dispositivo sumiu
                    fds[i] = -1;
                    printf("Teclado desconectado\n");
                    input_usb_clear();
                    break;
                }
                if (r != (ssize_t)sizeof ev)
                    break;
                //value: 0=release, 1=press, 2=repeat (ignoramos repeat)
                if (ev.type == EV_KEY && (ev.value == 0 || ev.value == 1))
                    input_usb_key_at(ev.code, ev.value == 1,
                                     mono_ok[i] ? (uint64_t)ev.time.tv_sec * 1000000000ull +
                                                  (uint64_t)ev.time.tv_usec * 1000ull : 0);
            }
        }
    }

    //re-scan periódico
    rescan_ms += timeout_ms > 0 ? timeout_ms : 1;
    if (rescan_ms >= 2000) {
        rescan_ms = 0;
        int alive = 0; //teclados ainda abertos
        for (int i = 0; i < n_fds; i++)
            if (fds[i] >= 0) alive++;
        if (alive == 0)
            open_keyboards();
    }
}

//thread do jogo só converte as teclas guardadas em Input (não lê o device)
void input_usb_poll(Input *in)
{
    input_usb_apply(in);
}