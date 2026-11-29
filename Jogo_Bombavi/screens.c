//telas fixas (abertura, menu, fim de jogo) em tiles 8x8
#include "screens.h"
#include "assets.h"
#include "coproc_driver.h"

#include <string.h>

#define BLINK_FRAMES 20 //~0,7 s a 30 fps

static uint8_t cur[TILE_ROWS][TILE_COLS]; //o que a tela deve mostrar
static int16_t shown[TILE_ROWS][TILE_COLS]; //o que o hardware mostra (-1 = desconhecido)
static ScreenId id; //tela aberta
static int tick; //contador de quadros para o pisca
static int blink_on = 1; //1 = texto piscante visível

//escreve um dígito (0..9) do placar
static void put_digit(int row, int col, int n)
{
    if (n < 0) n = 0; //limita a um dígito
    if (n > 9) n = 9;
    cur[row][col] = font_tile((char)('0' + n), 0);
}

//mostra ou apaga um trecho de texto (on = tiles originais, off = painel liso)
static void blink_region(int row, int col, int len, int on)
{
    for (int i = 0; i < len; i++)
        cur[row][col + i] = on ? SCREEN_MAP[id][row][col + i] : TL_PLATE_FILL;
}

void screen_open(ScreenId which, int wins_ba, int wins_vi)
{
    id = which;
    tick = 0;
    blink_on = 1;
    memcpy(cur, SCREEN_MAP[id], sizeof cur); //copia o mapa da tela
    memset(shown, 0xFF, sizeof shown); //tela desconhecida: desenha tudo

    if (id == SCR_MENU) { //placar do menu
        put_digit(MENU_SCORE_ROW, MENU_SCORE_COL_BA, wins_ba);
        put_digit(MENU_SCORE_ROW, MENU_SCORE_COL_VI, wins_vi);
    } else if (id >= SCR_END_BA) { //placar das telas finais
        put_digit(END_SCORE_ROW, END_SCORE_COL_BA, wins_ba);
        put_digit(END_SCORE_ROW, END_SCORE_COL_VI, wins_vi);
    }
}

void screen_text(int row, int col, const char *txt, int gold)
{
    for (int i = 0; txt[i] && col + i < TILE_COLS; i++) //para no fim do texto ou da linha
        cur[row][col + i] = font_tile(txt[i], gold);
}

void screen_tick(void)
{
    int on = ((++tick / BLINK_FRAMES) & 1) == 0; //alterna a cada BLINK_FRAMES
    if (on == blink_on) //nada mudou
        return;
    blink_on = on;
    if (id == SCR_TITLE)
        blink_region(TITLE_BLINK_ROW, TITLE_BLINK_COL, TITLE_BLINK_LEN, on);
    else if (id >= SCR_END_BA)
        blink_region(END_BLINK_ROW, END_BLINK_COL, END_BLINK_LEN, on);
}

void screen_draw(void)
{
    for (int r = 0; r < TILE_ROWS; r++) {
        for (int c = 0; c < TILE_COLS; c++) {
            if (cur[r][c] != shown[r][c]) { //só envia o tile que mudou
                coproc_bg_tile(TILE_BOTH, r, c, cur[r][c]);
                shown[r][c] = cur[r][c];
            }
        }
    }
}