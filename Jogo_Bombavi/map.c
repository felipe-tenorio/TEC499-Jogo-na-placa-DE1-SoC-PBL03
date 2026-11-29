//grade do cenário, colisão com a grade e desenho em tiles 8x8
#include "map.h"
#include "assets.h"

#include <string.h>

static uint8_t terrain[MAP_ROWS][MAP_COLS]; //metatile do chão de cada célula
static int8_t overlay[MAP_ROWS][MAP_COLS]; //metatile por cima (-1 = nenhum)
static uint32_t blockmask[MAP_ROWS][MAP_COLS]; //camadas bloqueadas em cada célula
static int16_t shown[TILE_ROWS][TILE_COLS]; //tile no hardware (-1 = desconhecido)
static int16_t tover[TILE_ROWS][TILE_COLS]; //tile por cima (-1 = nenhum)
static int tover_init; //1 = tover já foi limpo

void map_set_tile_override(int trow, int tcol, int tile)
{
    if (!tover_init) map_clear_tile_overrides(); //primeira vez: limpa a matriz
    if (trow >= 0 && trow < TILE_ROWS && tcol >= 0 && tcol < TILE_COLS) //dentro da tela
        tover[trow][tcol] = (int16_t)(tile < 0 ? -1 : tile);
}

void map_clear_tile_overrides(void)
{
    memset(tover, 0xFF, sizeof tover); //0xFFFF = -1 = nenhum
    tover_init = 1;
}

void map_text(int trow, int tcol, const char *txt)
{
    map_text_gold(trow, tcol, txt, 0); //texto branco
}

void map_text_gold(int trow, int tcol, const char *txt, int gold)
{
    for (int i = 0; txt[i]; i++) //um tile por letra
        map_set_tile_override(trow, tcol + i, font_tile(txt[i], gold));
}

int map_in(int row, int col)
{
    return row >= 0 && row < MAP_ROWS && col >= 0 && col < MAP_COLS;
}

void map_clear(void)
{
    memset(terrain, MT_GRAMA, sizeof terrain); //tudo grama
    memset(overlay, MT_NONE, sizeof overlay); //-1 = 0xFF
    memset(blockmask, 0, sizeof blockmask); //nada bloqueia
}

void map_set(int row, int col, int metatile, uint32_t block)
{
    if (!map_in(row, col)) return;
    terrain[row][col] = (uint8_t)metatile;
    blockmask[row][col] = block;
}

int map_get(int row, int col)
{
    return map_in(row, col) ? terrain[row][col] : MT_PAREDE; //fora do mapa conta como parede
}

void map_set_overlay(int row, int col, int metatile)
{
    if (map_in(row, col)) overlay[row][col] = (int8_t)metatile;
}

void map_set_block(int row, int col, uint32_t block)
{
    if (map_in(row, col)) blockmask[row][col] = block;
}

uint32_t map_get_block(int row, int col)
{
    return map_in(row, col) ? blockmask[row][col] : LAYER_ALL; //fora do mapa bloqueia tudo
}

Rect map_cell_rect(int row, int col)
{
    return (Rect){col * CELL_PX, row * CELL_PX, CELL_PX, CELL_PX};
}

void map_rect_cells(Rect r, int *r0, int *c0, int *r1, int *c1)
{
    int a = r.y / CELL_PX, b = r.x / CELL_PX; //primeira linha e coluna
    int c = (r.y + r.h - 1) / CELL_PX, d = (r.x + r.w - 1) / CELL_PX; //última linha e coluna

    //limita aos tamanhos do mapa
    if (a < 0) a = 0;
    if (b < 0) b = 0;
    if (c > MAP_ROWS - 1) c = MAP_ROWS - 1;
    if (d > MAP_COLS - 1) d = MAP_COLS - 1;
    *r0 = a; *c0 = b; *r1 = c; *c1 = d;
}

int map_rect_blocked(Rect r, uint32_t layer)
{
    if (r.x < 0 || r.y < 0 || r.x + r.w > SCREEN_W || r.y + r.h > SCREEN_H) //saiu da tela
        return 1;

    int r0, c0, r1, c1;
    map_rect_cells(r, &r0, &c0, &r1, &c1);
    for (int i = r0; i <= r1; i++)
        for (int j = c0; j <= c1; j++)
            if (blockmask[i][j] & layer) //célula bloqueia esta camada
                return 1;
    return 0;
}

void map_invalidate(void)
{
    memset(shown, 0xFF, sizeof shown); //tudo desconhecido, redesenha no próximo map_draw
}

//aparência da célula: grama em xadrez de dois tons
//sombra quando há parede/bloco logo acima
//parede na borda da arena desenhada como muro de pedra
static int look(int r, int c, int m)
{
    if (m == MT_GRAMA) {
        int up = r > 0 ? terrain[r - 1][c] : MT_PAREDE; //célula de cima
        int sh = up == MT_PAREDE || up == MT_BLOCO; //1 = tem sombra
        if ((r + c) & 1) return sh ? MT_GRAMA_B_SOMBRA : MT_GRAMA_B;
        return sh ? MT_GRAMA_SOMBRA : MT_GRAMA;
    }
    if (m == MT_PAREDE && (r == 2 || r == MAP_ROWS - 1 || c == 0 || c == MAP_COLS - 1)) //borda da arena
        return MT_BORDA;
    return m;
}

//cada célula vira 2x2 tiles, só escreve os que diferem do que está na tela
//TILE_BOTH grava nos dois tilemaps (não depende do swap)
void map_draw(void)
{
    static int started;
    if (!started) { map_invalidate(); started = 1; } //tela desconhecida no 1º desenho
    for (int r = 0; r < MAP_ROWS; r++) {
        for (int c = 0; c < MAP_COLS; c++) {
            int m = overlay[r][c] >= 0 ? overlay[r][c] : look(r, c, terrain[r][c]); //metatile a desenhar
            for (int k = 0; k < 4; k++) { //4 tiles: sup. esq., sup. dir., inf. esq., inf. dir.
                int tr = r * 2 + (k >> 1), tc = c * 2 + (k & 1);
                int t = METATILE[m][k];
                if (tover_init && tover[tr][tc] >= 0) //tile por cima tem prioridade
                    t = tover[tr][tc];
                if (t != shown[tr][tc]) { //só envia o que mudou
                    coproc_bg_tile(TILE_BOTH, tr, tc, t);
                    shown[tr][tc] = (int16_t)t;
                }
            }
        }
    }
}