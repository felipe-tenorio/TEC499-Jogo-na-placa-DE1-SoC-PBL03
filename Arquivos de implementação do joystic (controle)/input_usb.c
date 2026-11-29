//teclado e controles (gamepad) usb via api nativa do linux linux/input.h (evdev)
//roda em duas threads: input_usb_read() na thread de entrada e input_usb_apply() na thread do jogo;
//o estado das teclas e dos controles é protegido por key_mtx
//
//controles: dualshock 4 e qualquer gamepad com setas e 4 botões no mesmo lugar
//(gamesir, xbox, 8bitdo...). mapeamento por POSIÇÃO do botão:
//  setas            -> movimento (e navegação nos menus)
//  esquerda (□ / X) -> bomba (e confirmar nos menus)
//  direita  (○ / B) -> chute
//  em cima  (△ / Y) -> pause
//quem joga com o quê (refeito a cada controle ligado/desligado):
//  0 controles             -> teclado para BA e VI (como antes)
//  1 controle  + teclado   -> controle = VI, teclado = BA
//  1 controle, sem teclado -> controle = VI e aviso no terminal pedindo teclado ou outro controle
//  2 controles             -> 1º ligado = VI, 2º = BA
//as teclas do teclado de um jogador que está no controle são ignoradas (P continua pausando)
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

//códigos de botão que podem faltar nos headers mais antigos da placa (valores oficiais)
#ifndef BTN_SOUTH
#define BTN_SOUTH 0x130
#endif
#ifndef BTN_EAST
#define BTN_EAST 0x131
#endif
#ifndef BTN_NORTH
#define BTN_NORTH 0x133
#endif
#ifndef BTN_WEST
#define BTN_WEST 0x134
#endif
#ifndef BTN_DPAD_UP
#define BTN_DPAD_UP 0x220
#define BTN_DPAD_DOWN 0x221
#define BTN_DPAD_LEFT 0x222
#define BTN_DPAD_RIGHT 0x223
#endif
#ifndef BTN_TRIGGER_HAPPY1
#define BTN_TRIGGER_HAPPY1 0x2c0
#define BTN_TRIGGER_HAPPY4 0x2c3
#endif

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
#define P1_TODAS (P1_AXIS_X | P1_AXIS_Y | K_P1_BOMB | K_P1_KICK) //teclas do BA (sem o pause)
#define P2_TODAS (P2_AXIS_X | P2_AXIS_Y | K_P2_BOMB | K_P2_KICK) //teclas do VI (sem o pause)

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

//ações de um controle, antes de saber de qual jogador ele é
enum {
    PB_LEFT = 1u << 0, PB_RIGHT = 1u << 1, PB_UP = 1u << 2, PB_DOWN = 1u << 3,
    PB_BOMB = 1u << 4, PB_KICK = 1u << 5, PB_PAUSE = 1u << 6
};
#define PB_QTD 7
#define PB_DIR (PB_LEFT | PB_RIGHT | PB_UP | PB_DOWN)
//ação do controle -> ação do jogo, para BA (jogador 0) e VI (jogador 1)
static const unsigned PB_PARA_K[2][PB_QTD] = {
    {K_P1_LEFT, K_P1_RIGHT, K_P1_UP, K_P1_DOWN, K_P1_BOMB, K_P1_KICK, K_PAUSE},
    {K_P2_LEFT, K_P2_RIGHT, K_P2_UP, K_P2_DOWN, K_P2_BOMB, K_P2_KICK, K_PAUSE},
};
#define JOG_BA 0 //jogador 1 (teclas W A S D)
#define JOG_VI 1 //jogador 2 (setas)
static const char *const NOME_JOG[2] = {"BA", "VI"};

//como os botões do controle chegam (depende do driver do kernel)
enum {
    PERFIL_POSICIONAL, //padrão do linux por posição (hid-sony/hid-playstation, dualshock 4/dualsense)
    PERFIL_XBOX, //pelo nome da letra (driver xpad: xbox, gamesir/8bitdo em modo x-input)
    PERFIL_NUMERADO //botões numerados na ordem do hid (hid-generic: ds4 em kernel antigo, modo d-input)
};
static const char *const NOME_PERFIL[] = {"posicional", "xbox", "numerado"};

#define PAD_ANALOGICO 0 //0 = só as setas movem; 1 = o analógico esquerdo também move
#define MOVE_FRAMES 2 //tecla segurada = 1 passo a cada N frames
#define MAX_DEVS 8 //quantos event* podemos abrir ao mesmo tempo
#define RESCAN_MS 2000 //procura teclado/controle novo a cada 2 s
#define AVISO_MS 10000 //repete o aviso "falta teclado ou controle" a cada 10 s

static unsigned held; //teclas do teclado seguradas agora
static unsigned pressed; //teclas do teclado apertadas desde o último quadro
static unsigned pressed_pad; //ações de controle apertadas desde o último quadro (já como K_*)
static unsigned kbd_blk; //teclas do teclado ignoradas (do jogador que está no controle)
static int prefer_x[2]; //1 = na diagonal vale o eixo x (última direção apertada)
static unsigned tick; //contador para o passo da tecla segurada
static int debug; //1 = imprime cada tecla/botão (variável JOGO_USB_DEBUG)

//teclados e controles abertos
enum { DEV_TECLADO, DEV_CONTROLE };
typedef struct {
    int aberto; //1 = posição em uso (0 = livre; o array começa zerado)
    int fd; //descritor do event*
    int mono; //1 = ev.time vem em CLOCK_MONOTONIC
    int tipo; //DEV_TECLADO ou DEV_CONTROLE
    char no[32]; //"event3"
    char nome[128]; //nome dado pelo kernel
    //só para controles (usados pela thread de entrada):
    int perfil; //PERFIL_*
    unsigned cod_bomba, cod_chute, cod_pause; //códigos BTN_* de □, ○ e △ neste controle
    int dpad_happy; //1 = setas chegam como BTN_TRIGGER_HAPPY1..4 (xpad com dpad_to_buttons)
    int tem_analog; //1 = analógico esquerdo em ABS_X/ABS_Y
    int ax_c[2], ax_lim[2]; //centro e limiar do analógico (x, y)
    unsigned hat, dbtn, stick, botoes; //ações (PB_*) por origem: hat, botões de seta, analógico, □○△
    unsigned ordem; //ordem de conexão (o primeiro controle é o do VI)
    //protegidos por key_mtx (lidos pela thread do jogo):
    unsigned pad_bits; //ações PB_* atuais do controle
    int jogador; //JOG_BA, JOG_VI ou -1 (nenhum)
} Dev;

static Dev devs[MAX_DEVS];
static unsigned seq_ordem; //contador da ordem de conexão
static int rescan_ms; //tempo desde a última procura
static int aviso_ms; //tempo desde o último aviso repetido
static int estado_ant = -1; //último modo impresso
static int warned; //1 = aviso de permissão já impresso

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
    if (is_pressed && (bit & kbd_blk)) { //jogador está no controle: ignora a tecla
        pthread_mutex_unlock(&key_mtx);
        return;
    }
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

//ações PB_* de um controle -> ações K_* do jogador dele
static unsigned pb_para_k(unsigned pb, int jogador)
{
    unsigned k = 0;
    if (jogador < 0)
        return 0;
    for (int i = 0; i < PB_QTD; i++)
        if (pb & (1u << i))
            k |= PB_PARA_K[jogador][i];
    return k;
}

//novo estado das ações de um controle: o que acabou de ser apertado vira "pressed"
static void pad_set(Dev *d, unsigned novo, uint64_t t_ns)
{
    pthread_mutex_lock(&key_mtx);
    unsigned subiu = novo & ~d->pad_bits; //apertado agora
    d->pad_bits = novo;
    if (subiu && d->jogador >= 0) {
        pressed_pad |= pb_para_k(subiu, d->jogador);
        perf_key_event(t_ns); //latência: mesmo caminho das teclas
        //a última direção apertada decide o eixo (sem diagonal), como no teclado
        if (subiu & (PB_LEFT | PB_RIGHT)) prefer_x[d->jogador] = 1;
        else if (subiu & (PB_UP | PB_DOWN)) prefer_x[d->jogador] = 0;
    }
    pthread_mutex_unlock(&key_mtx);
}

//traduz um evento do controle (EV_KEY / EV_ABS) em ações PB_*
static void pad_event(Dev *d, unsigned type, unsigned code, int value, uint64_t t_ns)
{
    if (type == EV_KEY) {
        if (value == 2) //auto-repeat: ignora
            return;
        int on = value != 0;
        unsigned b = 0; //ação do botão
        unsigned *alvo = &d->botoes; //origem que guarda essa ação

        if (code == d->cod_bomba) b = PB_BOMB;
        else if (code == d->cod_chute) b = PB_KICK;
        else if (code == d->cod_pause) b = PB_PAUSE;
        else if (code == BTN_DPAD_UP) { b = PB_UP; alvo = &d->dbtn; }
        else if (code == BTN_DPAD_DOWN) { b = PB_DOWN; alvo = &d->dbtn; }
        else if (code == BTN_DPAD_LEFT) { b = PB_LEFT; alvo = &d->dbtn; }
        else if (code == BTN_DPAD_RIGHT) { b = PB_RIGHT; alvo = &d->dbtn; }
        else if (d->dpad_happy && code >= BTN_TRIGGER_HAPPY1 && code <= BTN_TRIGGER_HAPPY4) {
            static const unsigned HAPPY[4] = {PB_LEFT, PB_RIGHT, PB_UP, PB_DOWN}; //ordem do xpad
            b = HAPPY[code - BTN_TRIGGER_HAPPY1];
            alvo = &d->dbtn;
        }

        if (debug)
            printf("[controle] %s botao 0x%03x %s%s\n", d->no, code, on ? "press" : "release",
                   b ? "" : " (nao usado)");
        if (!b)
            return;
        *alvo = on ? (*alvo | b) : (*alvo & ~b);
    } else if (type == EV_ABS) {
        if (code == ABS_HAT0X) { //setas como eixo: -1 esquerda, 1 direita
            d->hat = (d->hat & ~(PB_LEFT | PB_RIGHT)) | (value < 0 ? PB_LEFT : value > 0 ? PB_RIGHT : 0);
        } else if (code == ABS_HAT0Y) { //-1 cima, 1 baixo
            d->hat = (d->hat & ~(PB_UP | PB_DOWN)) | (value < 0 ? PB_UP : value > 0 ? PB_DOWN : 0);
        } else if (PAD_ANALOGICO && d->tem_analog && (code == ABS_X || code == ABS_Y)) {
            int i = code == ABS_Y; //0 = x, 1 = y
            int v = value - d->ax_c[i];
            unsigned menos = i ? PB_UP : PB_LEFT, mais = i ? PB_DOWN : PB_RIGHT;
            unsigned novo = v < -d->ax_lim[i] ? menos : v > d->ax_lim[i] ? mais : 0;
            if (((d->stick & (menos | mais)) == novo)) //analógico parado na mesma faixa
                return;
            d->stick = (d->stick & ~(menos | mais)) | novo;
        } else {
            return;
        }
        if (debug && (code == ABS_HAT0X || code == ABS_HAT0Y))
            printf("[controle] %s seta %s = %d\n", d->no, code == ABS_HAT0X ? "HAT0X" : "HAT0Y", value);
    } else {
        return;
    }
    pad_set(d, d->hat | d->dbtn | d->stick | d->botoes, t_ns);
}

void input_usb_apply(Input *in)
{
    pthread_mutex_lock(&key_mtx);

    unsigned prs = (pressed & ~kbd_blk) | pressed_pad; //apertadas neste quadro
    unsigned hold = held & ~kbd_blk; //seguradas: teclado...
    for (int i = 0; i < MAX_DEVS; i++) //...e controles
        if (devs[i].aberto && devs[i].jogador >= 0)
            hold |= pb_para_k(devs[i].pad_bits, devs[i].jogador);

    if (prs)
        perf_key_consumed(); //entrada -> lógica

    unsigned move = prs; //tecla nova sempre anda
    if (++tick >= MOVE_FRAMES) { //tecla segurada anda a cada MOVE_FRAMES
        tick = 0;
        move |= hold;
    }

    //converte as teclas de um jogador em dx/dy (-1, 0, 1), sem diagonal
    for (int p = 0; p < 2; p++) {
        unsigned l = p ? K_P2_LEFT : K_P1_LEFT, r = p ? K_P2_RIGHT : K_P1_RIGHT;
        unsigned u = p ? K_P2_UP : K_P1_UP, dn = p ? K_P2_DOWN : K_P1_DOWN;
        int x = !!(move & r) - !!(move & l);
        int y = !!(move & dn) - !!(move & u);
        if (x && y) { //diagonal: fica só um eixo
            if (prefer_x[p]) y = 0;
            else x = 0;
        }
        if (x) *(p ? &in->dx2 : &in->dx1) = x;
        if (y) *(p ? &in->dy2 : &in->dy1) = y;
    }

    //ações de um toque só valem quando a tecla é apertada
    if (prs & K_P1_BOMB) in->bomb1 = 1;
    if (prs & K_P2_BOMB) in->bomb2 = 1;
    if (prs & K_P1_KICK) in->kick1 = 1;
    if (prs & K_P2_KICK) in->kick2 = 1;
    if (prs & K_PAUSE) in->pause = 1;

    pressed = 0; //já foram consumidas
    pressed_pad = 0;
    pthread_mutex_unlock(&key_mtx);
}

//solta as teclas do teclado (teclado desligado)
static void kbd_clear(void)
{
    pthread_mutex_lock(&key_mtx);
    held = pressed = 0;
    pthread_mutex_unlock(&key_mtx);
}

void input_usb_clear(void)
{
    pthread_mutex_lock(&key_mtx);
    held = pressed = pressed_pad = 0;
    tick = 0;
    for (int i = 0; i < MAX_DEVS; i++) {
        Dev *d = &devs[i];
        d->hat = d->dbtn = d->stick = d->botoes = 0;
        d->pad_bits = 0;
    }
    pthread_mutex_unlock(&key_mtx);
}

//distribui os controles entre os jogadores: 1º ligado = VI, 2º = BA, demais sobram
static void reatribui(void)
{
    int lista[MAX_DEVS], n = 0;
    for (int i = 0; i < MAX_DEVS; i++) //controles abertos, em ordem de conexão
        if (devs[i].aberto && devs[i].tipo == DEV_CONTROLE) {
            int k = n++;
            while (k > 0 && devs[lista[k - 1]].ordem > devs[i].ordem) {
                lista[k] = lista[k - 1];
                k--;
            }
            lista[k] = i;
        }

    int mudou[MAX_DEVS] = {0};
    pthread_mutex_lock(&key_mtx);
    kbd_blk = 0;
    for (int k = 0; k < n; k++) {
        Dev *d = &devs[lista[k]];
        int novo = k == 0 ? JOG_VI : k == 1 ? JOG_BA : -1;
        if (novo != d->jogador) {
            d->jogador = novo;
            mudou[lista[k]] = 1;
        }
        if (novo == JOG_BA) kbd_blk |= P1_TODAS;
        if (novo == JOG_VI) kbd_blk |= P2_TODAS;
    }
    held &= ~kbd_blk; //solta o que o teclado segurava do jogador que foi para o controle
    pressed &= ~kbd_blk;
    for (int i = 0; i < MAX_DEVS; i++)
        if (mudou[i])
            pressed_pad = 0; //toques ainda não lidos eram do jogador antigo: descarta
    pthread_mutex_unlock(&key_mtx);

    for (int i = 0; i < MAX_DEVS; i++) //só esta thread altera "jogador": pode ler sem trava
        if (mudou[i]) {
            if (devs[i].jogador >= 0)
                printf("[controle] %s (%s) -> jogador %s\n", devs[i].no, devs[i].nome,
                       NOME_JOG[devs[i].jogador]);
            else
                printf("[controle] %s (%s) sobrando: so ha 2 jogadores\n", devs[i].no, devs[i].nome);
        }
}

//imprime o modo atual quando ele muda (e repete o aviso de falta de teclado/controle)
static void report_status(void)
{
    int kb = 0, pads = 0;
    for (int i = 0; i < MAX_DEVS; i++)
        if (devs[i].aberto) {
            if (devs[i].tipo == DEV_TECLADO) kb++;
            else pads++;
        }

    //0 nada, 1 só teclado, 2 teclado + 1 controle, 3 dois controles, 4 um controle sem teclado
    int estado = pads >= 2 ? 3 : pads == 1 ? (kb ? 2 : 4) : (kb ? 1 : 0);
    int repete = estado == 4 && aviso_ms >= AVISO_MS;
    if (estado == estado_ant && !repete)
        return;
    estado_ant = estado;
    aviso_ms = 0;

    switch (estado) {
    case 0:
        printf("[input] nenhum teclado ou controle encontrado em /dev/input/event*\n"
               "        conecte na USB-A e aguarde (nova busca a cada 2 s)\n");
        break;
    case 1:
        printf("[input] modo: teclado para os dois jogadores (BA: WASD B V | VI: setas Enter Shift)\n");
        break;
    case 2:
        printf("[input] modo: BA no teclado (WASD B V), VI no controle (setas, quadrado, bolinha, triangulo)\n");
        break;
    case 3:
        printf("[input] modo: BA e VI nos controles\n");
        break;
    case 4:
        printf("[input] AVISO: so ha 1 controle (jogador VI) e nenhum teclado.\n"
               "        Conecte um teclado ou outro controle para o jogador BA.\n");
        break;
    }
    fflush(stdout);
}

//parte com /dev/input/event* (linux/input.h)
#define BITS_LONG (sizeof(long) * 8)
#define NLONGS(n) ((n) / BITS_LONG + 1)
#define TEM_BIT(v, b) (((v)[(b) / BITS_LONG] >> ((b) % BITS_LONG)) & 1UL)

//o que um device sabe fazer (tipos de evento, teclas/botões e eixos)
typedef struct {
    unsigned long ev[NLONGS(EV_MAX)];
    unsigned long key[NLONGS(KEY_MAX)];
    unsigned long abs[NLONGS(ABS_MAX)];
} Caps;

static void read_caps(int fd, Caps *c)
{
    memset(c, 0, sizeof *c);
    if (ioctl(fd, EVIOCGBIT(0, sizeof c->ev), c->ev) < 0)
        return;
    if (TEM_BIT(c->ev, EV_KEY))
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof c->key), c->key);
    if (TEM_BIT(c->ev, EV_ABS))
        ioctl(fd, EVIOCGBIT(EV_ABS, sizeof c->abs), c->abs);
}

//controle: tem botões de gamepad/joystick (BTN_TRIGGER..BTN_THUMBR = 0x120..0x13e)
//(touchpad e sensores de movimento do ds4 são outros event* e não passam aqui)
static int caps_gamepad(const Caps *c)
{
    if (!TEM_BIT(c->ev, EV_KEY))
        return 0;
    for (unsigned b = BTN_JOYSTICK; b <= BTN_THUMBR; b++)
        if (TEM_BIT(c->key, b))
            return 1;
    return 0;
}

//teclado: tem teclas (EV_KEY) e pelo menos A, W, S, D ou setas
static int caps_keyboard(const Caps *c)
{
    if (!TEM_BIT(c->ev, EV_KEY))
        return 0;
    static const int need[] = {KEY_A, KEY_W, KEY_S, KEY_D, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN};
    for (size_t i = 0; i < sizeof need / sizeof need[0]; i++)
        if (TEM_BIT(c->key, need[i]))
            return 1;
    return 0;
}

//escolhe como ler □, ○ e △ neste controle
//JOGO_CONTROLE_PERFIL=posicional|xbox|numerado força um perfil (se a detecção errar)
static void setup_pad(Dev *d, const Caps *c, unsigned vendor)
{
    const char *env = getenv("JOGO_CONTROLE_PERFIL");
    unsigned base = TEM_BIT(c->key, BTN_SOUTH) ? BTN_GAMEPAD : BTN_JOYSTICK; //1º botão numerado

    if (env && strcmp(env, "posicional") == 0) d->perfil = PERFIL_POSICIONAL;
    else if (env && strcmp(env, "xbox") == 0) d->perfil = PERFIL_XBOX;
    else if (env && strcmp(env, "numerado") == 0) d->perfil = PERFIL_NUMERADO;
    else if (base == BTN_JOYSTICK)
        d->perfil = PERFIL_NUMERADO; //joystick hid genérico: botões 1, 2, 3... (0x120...)
    else if (vendor == 0x054c && (TEM_BIT(c->key, BTN_C) || TEM_BIT(c->key, BTN_Z)))
        d->perfil = PERFIL_NUMERADO; //sony com hid-generic (kernel antigo): 1=□ 2=✕ 3=○ 4=△
    else if (vendor == 0x054c)
        d->perfil = PERFIL_POSICIONAL; //sony com hid-sony/hid-playstation: dualshock 4 / dualsense
    else
        d->perfil = PERFIL_XBOX; //demais (xpad, modo android A B C X Y Z): padrão xbox

    switch (d->perfil) {
    case PERFIL_POSICIONAL: //cada código é uma posição
        d->cod_bomba = BTN_WEST; //esquerda (□)
        d->cod_chute = BTN_EAST; //direita (○)
        d->cod_pause = BTN_NORTH; //em cima (△)
        break;
    case PERFIL_XBOX: //o xpad usa o nome da letra: X fica à esquerda e Y em cima
        d->cod_bomba = 0x133; //BTN_X (esquerda: X da gamesir/xbox)
        d->cod_chute = 0x131; //BTN_B (direita: B)
        d->cod_pause = 0x134; //BTN_Y (em cima: Y)
        break;
    default: //ordem do hid usada pelo ds4 e pelos controles d-input: 1=□ 2=✕ 3=○ 4=△
        d->cod_bomba = base + 0;
        d->cod_chute = base + 2;
        d->cod_pause = base + 3;
        break;
    }

    //setas: ABS_HAT0X/Y (maioria), BTN_DPAD_* ou BTN_TRIGGER_HAPPY1..4 (xpad em alguns controles)
    d->dpad_happy = !TEM_BIT(c->abs, ABS_HAT0X) && !TEM_BIT(c->key, BTN_DPAD_UP) &&
                    TEM_BIT(c->key, BTN_TRIGGER_HAPPY1);
}

//lê centro e limiar do analógico esquerdo (meio curso)
static void setup_analog(Dev *d, const Caps *c)
{
    d->tem_analog = 0;
    if (!PAD_ANALOGICO || !TEM_BIT(c->abs, ABS_X) || !TEM_BIT(c->abs, ABS_Y))
        return;
    for (int i = 0; i < 2; i++) {
        struct input_absinfo ai;
        if (ioctl(d->fd, EVIOCGABS(i ? ABS_Y : ABS_X), &ai) < 0)
            return;
        d->ax_c[i] = (ai.minimum + ai.maximum) / 2;
        d->ax_lim[i] = (ai.maximum - ai.minimum) / 4; //metade do caminho até a borda
    }
    d->tem_analog = 1;
}

//fecha um device; avisa e solta as teclas/botões dele
static void close_dev(int i, int avisar)
{
    Dev *d = &devs[i];
    if (!d->aberto)
        return;
    close(d->fd);

    pthread_mutex_lock(&key_mtx);
    d->aberto = 0;
    d->fd = -1;
    d->jogador = -1;
    d->pad_bits = 0;
    d->hat = d->dbtn = d->stick = d->botoes = 0;
    pthread_mutex_unlock(&key_mtx);

    if (d->tipo == DEV_TECLADO) {
        kbd_clear();
        if (avisar) printf("Teclado desconectado (%s)\n", d->no);
    } else {
        if (avisar) printf("Controle desconectado (%s)\n", d->no);
        reatribui(); //o controle que sobrou vira o do VI
    }
}

//fecha todos os devices abertos
static void close_all(void)
{
    for (int i = 0; i < MAX_DEVS; i++)
        close_dev(i, 0);
    reatribui();
}

//procura teclados e controles NOVOS em /dev/input (os já abertos continuam como estão)
static void scan_devices(void)
{
    DIR *dir = opendir("/dev/input");
    if (!dir) {
        if (!warned) {
            printf("[input] nao consegui abrir /dev/input: %s\n"
                   "        (rode com sudo ou coloque o usuario no grupo 'input')\n",
                   strerror(errno));
            warned = 1;
        }
        return;
    }

    int novo_pad = 0;
    struct dirent *de;
    while ((de = readdir(dir)) != NULL) {
        if (strncmp(de->d_name, "event", 5) != 0) //só arquivos event*
            continue;

        int livre = -1, ja_aberto = 0;
        for (int i = 0; i < MAX_DEVS; i++) {
            if (devs[i].aberto && strcmp(devs[i].no, de->d_name) == 0) ja_aberto = 1;
            if (!devs[i].aberto && livre < 0) livre = i;
        }
        if (ja_aberto)
            continue;
        if (livre < 0) //todas as posições ocupadas
            break;

        char path[300];
        snprintf(path, sizeof path, "/dev/input/%s", de->d_name);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0)
            continue;

        Caps c;
        read_caps(fd, &c);
        int tipo = caps_gamepad(&c) ? DEV_CONTROLE : caps_keyboard(&c) ? DEV_TECLADO : -1;
        if (tipo < 0) { //mouse, botões, sensores etc.
            close(fd);
            continue;
        }

        Dev *d = &devs[livre]; //posição livre: a thread do jogo ainda não olha para ela
        memset(d, 0, sizeof *d);
        d->fd = fd;
        d->tipo = tipo;
        d->jogador = -1;
        snprintf(d->no, sizeof d->no, "%.*s", (int)sizeof d->no - 1, de->d_name);
        strcpy(d->nome, "(desconhecido)");
        ioctl(fd, EVIOCGNAME(sizeof d->nome), d->nome); //nome amigável (opcional)
        d->nome[sizeof d->nome - 1] = '\0';
#ifdef EVIOCSCLOCKID
        { //carimbo dos eventos no relógio monotônico (perf)
            int clk = CLOCK_MONOTONIC;
            d->mono = ioctl(fd, EVIOCSCLOCKID, &clk) == 0;
        }
#endif

        pthread_mutex_lock(&key_mtx); //pronto: passa a contar
        d->aberto = 1;
        pthread_mutex_unlock(&key_mtx);

        if (tipo == DEV_TECLADO) {
            printf("Teclado aberto: %s (%s)\n", path, d->nome);
        } else {
            struct input_id id;
            memset(&id, 0, sizeof id);
            ioctl(fd, EVIOCGID, &id);
            setup_pad(d, &c, id.vendor);
            setup_analog(d, &c);
            d->ordem = ++seq_ordem;
            novo_pad = 1;
            printf("Controle aberto: %s (%s) usb %04x:%04x, perfil %s "
                   "(bomba 0x%03x, chute 0x%03x, pause 0x%03x)\n",
                   path, d->nome, id.vendor, id.product, NOME_PERFIL[d->perfil],
                   d->cod_bomba, d->cod_chute, d->cod_pause);
        }
    }
    closedir(dir);

    if (novo_pad)
        reatribui();
}

int input_usb_init(void)
{
    debug = getenv("JOGO_USB_DEBUG") != NULL;
    for (int i = 0; i < MAX_DEVS; i++) {
        devs[i].aberto = 0;
        devs[i].fd = -1;
        devs[i].jogador = -1;
    }
    rescan_ms = 0;
    aviso_ms = 0;
    estado_ant = -1;
    warned = 0;
    input_usb_clear();

    scan_devices();
    report_status();
    return 0; //sempre "ok": mesmo sem teclado/controle o jogo sobe e tenta de novo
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
    int map[MAX_DEVS], n = 0; //map: posição em pfd -> índice em devs
    int saiu = 0; //algum device desconectado neste ciclo

    for (int i = 0; i < MAX_DEVS; i++)
        if (devs[i].aberto) { pfd[n].fd = devs[i].fd; pfd[n].events = POLLIN; map[n++] = i; }

    if (n == 0) { //sem teclado nem controle: só espera
        struct timespec ts = {timeout_ms / 1000, (long)(timeout_ms % 1000) * 1000000L};
        nanosleep(&ts, NULL);
    } else if (poll(pfd, (nfds_t)n, timeout_ms) > 0) {
        for (int k = 0; k < n; k++) {
            int i = map[k];
            Dev *d = &devs[i];
            if (!(pfd[k].revents & (POLLIN | POLLERR | POLLHUP)))
                continue;
            struct input_event ev;
            for (;;) { //lê todos os eventos pendentes
                ssize_t r = read(d->fd, &ev, sizeof ev);
                if (r < 0) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) //acabaram os eventos
                        break;
                    close_dev(i, 1); //dispositivo sumiu
                    saiu = 1;
                    break;
                }
                if (r != (ssize_t)sizeof ev)
                    break;
                uint64_t t = d->mono ? (uint64_t)ev.time.tv_sec * 1000000000ull +
                                       (uint64_t)ev.time.tv_usec * 1000ull : 0;
                if (d->tipo == DEV_CONTROLE) {
                    pad_event(d, ev.type, ev.code, ev.value, t);
                } else if (ev.type == EV_KEY && (ev.value == 0 || ev.value == 1)) {
                    //value: 0=release, 1=press, 2=repeat (ignoramos repeat)
                    input_usb_key_at(ev.code, ev.value == 1, t);
                }
            }
        }
    }

    //re-scan periódico: teclado ou controle ligado com o jogo rodando
    int dt = timeout_ms > 0 ? timeout_ms : 1;
    rescan_ms += dt;
    aviso_ms += dt;
    if (rescan_ms >= RESCAN_MS) {
        rescan_ms = 0;
        scan_devices();
        report_status();
    } else if (saiu) {
        report_status();
    }
}

//thread do jogo só converte as teclas guardadas em Input (não lê o device)
void input_usb_poll(Input *in)
{
    input_usb_apply(in);
}
