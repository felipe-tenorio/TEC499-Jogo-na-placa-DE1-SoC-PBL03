//test_controle.c: controles usb (input_usb.c) sem hardware
//inclui o input_usb.c para simular teclados e controles direto na tabela devs[]
//rodar no pc (na pasta do jogo):
//  gcc -std=c99 -O2 -Wall -Wextra -pthread -I. -o teste_controle tests/test_controle.c perf.c -lrt && ./teste_controle
#include "input_usb.c"

static int fails; //quantidade de falhas
#define CHECK(c, msg) do { if (!(c)) { printf("  FALHOU: %s\n", msg); fails++; } else printf("  ok: %s\n", msg); } while (0)

//botões de um controle falso
typedef struct { unsigned btn[24]; int nbtn; int hat; int analog; unsigned vendor; } Modelo;

static const Modelo DS4_NOVO = { //hid-sony (kernel >= 4.10) / hid-playstation
    {BTN_SOUTH, BTN_EAST, BTN_NORTH, BTN_WEST, BTN_TL, BTN_TR, BTN_TL2, BTN_TR2,
     BTN_SELECT, BTN_START, BTN_MODE, BTN_THUMBL, BTN_THUMBR}, 13, 1, 1, 0x054c};
static const Modelo DS4_ANTIGO = { //hid-generic: 14 botões numerados a partir de 0x130
    {0x130, 0x131, 0x132, 0x133, 0x134, 0x135, 0x136, 0x137, 0x138, 0x139, 0x13a, 0x13b, 0x13c, 0x13d},
    14, 1, 1, 0x054c};
static const Modelo GAMESIR_XINPUT = { //xpad (gamesir/xbox em modo x-input)
    {BTN_A, BTN_B, BTN_X, BTN_Y, BTN_TL, BTN_TR, BTN_SELECT, BTN_START, BTN_MODE, BTN_THUMBL, BTN_THUMBR},
    11, 1, 1, 0x3537};
static const Modelo GAMESIR_ANDROID = { //modo android (hid): A B C X Y Z L1 R1 ... a partir de 0x130
    {0x130, 0x131, 0x132, 0x133, 0x134, 0x135, 0x136, 0x137, 0x13a, 0x13b, 0x13c}, 11, 1, 1, 0x3537};
static const Modelo GENERICO_DINPUT = { //joystick hid genérico (botões 0x120...)
    {0x120, 0x121, 0x122, 0x123, 0x124, 0x125, 0x126, 0x127, 0x128, 0x129}, 10, 1, 0, 0x0079};
static const Modelo XPAD_DPAD_BOTOES = { //xpad com setas como BTN_TRIGGER_HAPPY1..4
    {BTN_A, BTN_B, BTN_X, BTN_Y, BTN_START, BTN_TRIGGER_HAPPY1, BTN_TRIGGER_HAPPY1 + 1,
     BTN_TRIGGER_HAPPY1 + 2, BTN_TRIGGER_HAPPY1 + 3}, 9, 0, 0, 0x045e};

static void set_bit_(unsigned long *v, unsigned b) { v[b / BITS_LONG] |= 1UL << (b % BITS_LONG); }

//liga um controle falso na posição i
static Dev *liga_pad(int i, const Modelo *m)
{
    Caps c;
    memset(&c, 0, sizeof c);
    set_bit_(c.ev, EV_KEY);
    for (int k = 0; k < m->nbtn; k++) set_bit_(c.key, m->btn[k]);
    if (m->hat) { set_bit_(c.ev, EV_ABS); set_bit_(c.abs, ABS_HAT0X); set_bit_(c.abs, ABS_HAT0Y); }
    Dev *d = &devs[i];
    memset(d, 0, sizeof *d);
    d->fd = -1; d->tipo = DEV_CONTROLE; d->jogador = -1; d->aberto = 1;
    snprintf(d->no, sizeof d->no, "event%d", 10 + i);
    snprintf(d->nome, sizeof d->nome, "controle falso %d", i);
    if (!caps_gamepad(&c) || caps_keyboard(&c)) printf("  (modelo nao reconhecido como controle)\n");
    setup_pad(d, &c, m->vendor);
    if (m->analog) { d->tem_analog = 1; d->ax_c[0] = d->ax_c[1] = 128; d->ax_lim[0] = d->ax_lim[1] = 64; }
    d->ordem = ++seq_ordem;
    reatribui();
    return d;
}

static void liga_teclado(int i)
{
    Dev *d = &devs[i];
    memset(d, 0, sizeof *d);
    d->fd = -1; d->tipo = DEV_TECLADO; d->jogador = -1; d->aberto = 1;
    snprintf(d->no, sizeof d->no, "event%d", i);
}

static void desliga_tudo(void)
{
    for (int i = 0; i < MAX_DEVS; i++) close_dev(i, 0);
    reatribui();
    input_usb_clear();
    estado_ant = -1;
}

static Input quadro(void) { Input in; memset(&in, 0, sizeof in); input_usb_apply(&in); return in; }
//aperta e solta um botão do controle, devolve o Input do quadro
static Input toque(Dev *d, unsigned code)
{
    pad_event(d, EV_KEY, code, 1, 0);
    Input in = quadro();
    pad_event(d, EV_KEY, code, 0, 0);
    quadro();
    return in;
}
static Input tecla(unsigned code) { input_usb_key(code, 1); Input in = quadro(); input_usb_key(code, 0); quadro(); return in; }
static Input hat(Dev *d, unsigned eixo, int v) { pad_event(d, EV_ABS, eixo, v, 0); Input in = quadro(); pad_event(d, EV_ABS, eixo, 0, 0); quadro(); return in; }

int main(void)
{
    perf_init();
    for (int i = 0; i < MAX_DEVS; i++) { devs[i].fd = -1; devs[i].jogador = -1; }

    printf("[sem controle: teclado para os dois]\n");
    liga_teclado(0);
    reatribui(); report_status();
    CHECK(estado_ant == 1, "modo teclado");
    CHECK(tecla(KEY_B).bomb1 && tecla(KEY_ENTER).bomb2, "B = bomba BA, Enter = bomba VI");
    CHECK(tecla(KEY_LEFT).dx2 == -1 && tecla(KEY_D).dx1 == 1, "setas movem VI, WASD move BA");

    printf("\n[1 controle (DualShock 4) + teclado: controle = VI, teclado = BA]\n");
    Dev *ds4 = liga_pad(1, &DS4_NOVO);
    report_status();
    CHECK(ds4->perfil == PERFIL_POSICIONAL, "DS4 detectado como perfil posicional");
    CHECK(ds4->jogador == JOG_VI && estado_ant == 2, "controle vai para o VI");
    CHECK(toque(ds4, BTN_WEST).bomb2, "quadrado = bomba do VI");
    CHECK(toque(ds4, BTN_EAST).kick2, "bolinha = chute do VI");
    CHECK(toque(ds4, BTN_NORTH).pause, "triangulo = pause");
    { Input z = toque(ds4, BTN_SOUTH); Input v; memset(&v, 0, sizeof v);
      CHECK(memcmp(&z, &v, sizeof z) == 0, "X do DS4 nao faz nada"); }
    CHECK(hat(ds4, ABS_HAT0X, -1).dx2 == -1 && hat(ds4, ABS_HAT0Y, 1).dy2 == 1, "setas do controle movem o VI");
    CHECK(tecla(KEY_LEFT).dx2 == 0 && tecla(KEY_ENTER).bomb2 == 0, "setas/Enter do teclado nao mexem mais no VI");
    CHECK(tecla(KEY_A).dx1 == -1 && tecla(KEY_B).bomb1, "BA continua no teclado");
    CHECK(tecla(KEY_P).pause, "P do teclado ainda pausa");

    printf("\n[menus pelo controle]\n");
    CHECK(hat(ds4, ABS_HAT0Y, -1).dy2 == -1, "seta para cima navega (dy = -1)");
    CHECK(toque(ds4, BTN_WEST).bomb2, "quadrado confirma (bomb2, o mesmo que Enter)");

    printf("\n[seta segurada: 1 passo a cada 2 quadros, sem diagonal]\n");
    pad_event(ds4, EV_ABS, ABS_HAT0X, 1, 0);
    int passos = 0;
    for (int q = 0; q < 10; q++) passos += quadro().dx2 == 1;
    CHECK(passos >= 5 && passos <= 6, "segurar a seta anda ~1 passo a cada 2 quadros");
    pad_event(ds4, EV_ABS, ABS_HAT0Y, 1, 0);
    Input dg = quadro();
    CHECK(dg.dy2 == 1 && dg.dx2 == 0, "duas setas: vale a ultima apertada (sem diagonal)");
    pad_event(ds4, EV_ABS, ABS_HAT0X, 0, 0); pad_event(ds4, EV_ABS, ABS_HAT0Y, 0, 0);
    quadro(); quadro();
    CHECK(quadro().dx2 == 0 && quadro().dy2 == 0, "soltou: para");

    printf("\n[analogico esquerdo]\n");
    pad_event(ds4, EV_ABS, ABS_X, 130, 0);
    CHECK(quadro().dx2 == 0, "analogico no centro nao anda");
    pad_event(ds4, EV_ABS, ABS_X, 250, 0);
    CHECK(quadro().dx2 == 1, "analogico para a direita anda");
    pad_event(ds4, EV_ABS, ABS_X, 128, 0); quadro(); quadro();

    printf("\n[2 controles: 1o = VI, 2o = BA]\n");
    Dev *gs = liga_pad(2, &GAMESIR_XINPUT);
    report_status();
    CHECK(gs->perfil == PERFIL_XBOX, "GameSir (x-input) detectado como perfil xbox");
    CHECK(gs->jogador == JOG_BA && ds4->jogador == JOG_VI && estado_ant == 3, "2o controle vai para o BA");
    CHECK(toque(gs, BTN_X).bomb1 && toque(gs, BTN_B).kick1 && toque(gs, BTN_Y).pause,
          "GameSir: X = bomba, B = chute, Y = pause do BA");
    CHECK(toque(gs, BTN_A).bomb1 == 0, "A da GameSir nao faz nada");
    CHECK(tecla(KEY_B).bomb1 == 0 && tecla(KEY_A).dx1 == 0, "teclado nao mexe mais no BA");
    CHECK(toque(ds4, BTN_WEST).bomb2 && !toque(ds4, BTN_WEST).bomb1, "cada controle so controla o seu jogador");

    printf("\n[controle do VI desligado: o que sobra vira VI]\n");
    pad_event(gs, EV_ABS, ABS_HAT0X, -1, 0); //BA segurando a seta
    close_dev(1, 0);
    report_status();
    CHECK(gs->jogador == JOG_VI && estado_ant == 2, "GameSir passa para o VI, BA volta ao teclado");
    { int a = 0; for (int q = 0; q < 4; q++) { Input in = quadro(); a += in.dx2 == -1; if (in.dx1) a = -99; }
      CHECK(a > 0, "seta que ja estava segurada continua valendo, agora para o VI"); }
    pad_event(gs, EV_ABS, ABS_HAT0X, 0, 0); quadro(); quadro();
    CHECK(tecla(KEY_A).dx1 == -1, "BA anda de novo pelo teclado");

    printf("\n[1 controle e nenhum teclado: aviso no terminal]\n");
    close_dev(0, 0);
    report_status();
    CHECK(estado_ant == 4, "aviso pedindo teclado ou outro controle");
    aviso_ms = AVISO_MS;
    report_status();
    CHECK(aviso_ms == 0, "aviso repetido a cada 10 s");
    CHECK(toque(gs, BTN_X).bomb2, "o controle continua jogando com o VI");
    liga_teclado(0); report_status();
    CHECK(estado_ant == 2, "teclado ligado: aviso some, modo teclado + controle");

    printf("\n[perfis: DS4 em kernel antigo, genericos e setas como botoes]\n");
    desliga_tudo();
    liga_teclado(0);
    Dev *old = liga_pad(1, &DS4_ANTIGO);
    CHECK(old->perfil == PERFIL_NUMERADO, "DS4 com hid-generic = perfil numerado");
    CHECK(toque(old, 0x130).bomb2 && toque(old, 0x132).kick2 && toque(old, 0x133).pause,
          "numerado: botao 1 (quadrado) bomba, 3 (bolinha) chute, 4 (triangulo) pause");
    desliga_tudo();
    Dev *and = liga_pad(1, &GAMESIR_ANDROID);
    CHECK(and->perfil == PERFIL_XBOX, "GameSir em modo android (A B C X Y Z) = perfil xbox");
    CHECK(toque(and, 0x133).bomb2 && toque(and, 0x131).kick2 && toque(and, 0x134).pause,
          "modo android: X = bomba, B = chute, Y = pause");
    desliga_tudo();
    Dev *gen = liga_pad(1, &GENERICO_DINPUT);
    CHECK(gen->perfil == PERFIL_NUMERADO && gen->cod_bomba == 0x120, "joystick generico (0x120...) = numerado");
    CHECK(toque(gen, 0x120).bomb2 && toque(gen, 0x122).kick2 && toque(gen, 0x123).pause, "generico: botoes 1, 3 e 4");
    desliga_tudo();
    Dev *xb = liga_pad(1, &XPAD_DPAD_BOTOES);
    CHECK(xb->dpad_happy, "setas como BTN_TRIGGER_HAPPY detectadas");
    CHECK(toque(xb, BTN_TRIGGER_HAPPY1).dx2 == -1 && toque(xb, BTN_TRIGGER_HAPPY1 + 2).dy2 == -1,
          "HAPPY1 = esquerda, HAPPY3 = cima");
    desliga_tudo();
    setenv("JOGO_CONTROLE_PERFIL", "posicional", 1);
    Dev *forc = liga_pad(1, &GAMESIR_XINPUT);
    CHECK(forc->perfil == PERFIL_POSICIONAL && forc->cod_bomba == BTN_WEST, "JOGO_CONTROLE_PERFIL forca o perfil");
    unsetenv("JOGO_CONTROLE_PERFIL");

    printf("\n%s (%d falhas)\n", fails ? "HA FALHAS" : "TUDO OK", fails);
    return fails;
}
