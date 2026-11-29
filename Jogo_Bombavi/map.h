//grade do cenário (20 x 15 blocos de 16x16 pixels) e sua colisão
//cada bloco lógico vira 2x2 tiles (tabela METATILE em assets.h)

#ifndef MAP_H
#define MAP_H //o mapa só guarda e desenha, quem decide o que é bomba ou fogo é o jogo

#include <stdint.h>
#include "coproc_driver.h" //limites da tela e alvos do tilemap
#include "collision.h"

#define CELL_PX 16 //tamanho da célula em pixels
#define MAP_COLS (TILE_COLS / 2) //20
#define MAP_ROWS (TILE_ROWS / 2) //15

void map_clear(void); //tudo grama, sem bloqueio
int map_in(int row, int col); //1 se a célula está dentro do mapa
void map_set(int row, int col, int metatile, uint32_t block); //terreno e bloqueio
int map_get(int row, int col); //terreno
void map_set_overlay(int row, int col, int metatile); //MT_NONE remove
void map_set_block(int row, int col, uint32_t block); //só o bloqueio
uint32_t map_get_block(int row, int col);

//1 se o retângulo (px) sai da tela ou toca célula que bloqueia 'layer'
int map_rect_blocked(Rect r, uint32_t layer);
//células cobertas por um retângulo (já dentro dos limites)
void map_rect_cells(Rect r, int *r0, int *c0, int *r1, int *c1);
Rect map_cell_rect(int row, int col); //retângulo em pixels da célula

//tiles 8x8 "por cima" do cenário (hud: tempo, painel do pause)
//tile < 0 remove, map_clear_tile_overrides() remove todos
void map_set_tile_override(int trow, int tcol, int tile);
void map_clear_tile_overrides(void); //limpa os tiles superiores
void map_text(int trow, int tcol, const char *txt); //escreve com a fonte (assets.h)
void map_text_gold(int trow, int tcol, const char *txt, int gold); //gold=1: dourado

void map_invalidate(void); //força reenviar todos os tiles no próximo map_draw
void map_draw(void); //envia só os tiles que mudaram (via api do driver)

#endif