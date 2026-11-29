//gerado por tools/gen_visual.py, números dos tiles (memória padroes_tiles.mif) usados pelo código
#ifndef TILES_DATA_H
#define TILES_DATA_H
#include <stdint.h>

//metatiles 16x16 do cenário: {sup. esq., sup. dir., inf. esq., inf. dir.}
#define MTT_GRASS_A {0, 1, 2, 3}
#define MTT_GRASS_B {4, 5, 6, 7}
#define MTT_GRASS_A_SH {8, 9, 2, 3}
#define MTT_GRASS_B_SH {10, 11, 6, 7}
#define MTT_WALL {12, 13, 14, 15}
#define MTT_BORDER {16, 16, 16, 16}
#define MTT_BLOCK {17, 17, 18, 18}
#define MTT_ITEM_LIFE {19, 20, 21, 22}
#define MTT_ITEM_FIRE {23, 24, 25, 26}
#define MTT_ITEM_KICK {252, 253, 254, 255}

//fonte 8x8 (fundo = painel): branco e dourado (0 = não existe)
typedef struct { char ch; uint8_t white, gold; } FontEntry; //caractere, tile branco e tile dourado
static const FontEntry FONT[] = {
    {'A', 27, 70},
    {'B', 28, 71},
    {'C', 29, 72},
    {'D', 30, 0},
    {'E', 31, 73},
    {'F', 32, 0},
    {'G', 33, 74},
    {'H', 34, 0},
    {'I', 35, 75},
    {'J', 36, 76},
    {'K', 37, 0},
    {'L', 38, 77},
    {'M', 39, 78},
    {'N', 40, 79},
    {'O', 41, 80},
    {'P', 42, 81},
    {'Q', 43, 0},
    {'R', 44, 82},
    {'S', 45, 83},
    {'T', 46, 84},
    {'U', 47, 85},
    {'V', 48, 86},
    {'W', 49, 0},
    {'X', 50, 0},
    {'Y', 51, 0},
    {'Z', 52, 0},
    {'0', 53, 0},
    {'1', 54, 0},
    {'2', 55, 0},
    {'3', 56, 0},
    {'4', 57, 0},
    {'5', 58, 0},
    {'6', 59, 0},
    {'7', 60, 0},
    {'8', 61, 0},
    {'9', 62, 0},
    {'!', 63, 87},
    {':', 64, 0},
    {'.', 65, 0},
    {'-', 66, 0},
    {'>', 67, 0},
    {'?', 68, 0},
    {' ', 69, 0},
};
#define TL_PLATE_FILL 69 //painel liso (= espaço)

//moldura dos painéis
#define TL_FRAME_TL 88
#define TL_FRAME_T 89
#define TL_FRAME_TR 90
#define TL_FRAME_L 91
#define TL_FRAME_R 92
#define TL_FRAME_BL 93
#define TL_FRAME_B 94
#define TL_FRAME_BR 95

//dígitos grandes 8x16 do relógio do hud: [0..9], 10 = ':', 11 = apagado
static const uint8_t BIGDIGIT_TOP[12] = {96, 98, 100, 102, 104, 106, 108, 110, 112, 114, 116, 118};
static const uint8_t BIGDIGIT_BOT[12] = {97, 99, 101, 103, 105, 107, 109, 111, 113, 115, 117, 118};
#define TL_HUD_BG 123 //fundo do hud
#define HUD_TIME_COL 17 //mm:ss nas colunas 17..21, linhas 1 e 2
#define TL_USED 256 //tiles usados na memória

#endif