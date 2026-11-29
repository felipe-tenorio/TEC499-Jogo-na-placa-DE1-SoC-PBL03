#ifndef ASSETS_H //liga o jogo ao que está desenhado na memória de vídeo
#define ASSETS_H

#include <stdint.h>
#include "tiles_data.h" //número dos tiles

//metatiles do cenário: cada um é um bloco 16x16 formado por 4 tiles 8x8
enum {
    MT_GRAMA = 0, //grama
    MT_PAREDE, //parede fixa
    MT_BLOCO, //bloco destrutível
    MT_HUD, //faixa superior, o HUD_MAP desenha
    MT_ITEM_VIDA, //item vida extra no chão
    MT_ITEM_FOGO, //item fogo extra no chão
    MT_ITEM_CHUTE, //item chutar bomba no chão
    MT_GRAMA_B, //visual da grama (segundo tom do xadrez)
    MT_GRAMA_SOMBRA, //visual da grama com sombra
    MT_GRAMA_B_SOMBRA, //segundo tom da grama com sombra
    MT_BORDA, //muro da borda da arena
    MT_CONTAR //quantidade de metatiles
};

//tiles gerados para melhorar o visual do jogo
#define MT_NONE (-1) //sem overlay
//números dos tiles vêm de tiles_data.h (gerado por tools/gen_visual.py)
static const uint8_t METATILE[MT_CONTAR][4] = {
    MTT_GRASS_A,
    MTT_WALL,
    MTT_BLOCK,
    {TL_HUD_BG, TL_HUD_BG, TL_HUD_BG, TL_HUD_BG}, //MT_HUD fundo liso do hud
    MTT_ITEM_LIFE,
    MTT_ITEM_FIRE,
    MTT_ITEM_KICK,
    MTT_GRASS_B,
    MTT_GRASS_A_SH,
    MTT_GRASS_B_SH,
    MTT_BORDER,
};

//padrão de sprites dos elementos do jogo em padroes_sprites.mif

//posições do sprite dos jogadores
enum { DIR_BAIXO = 0, //para baixo
       DIR_CIMA, //para cima
       DIR_LADO, //para o lado (direita)
       DIR_COUNT //quantidade de direções
    };

#define ANIM_FRAMES 3 //quantidade de frames para animação

static const uint8_t JOGADOR_PAT[2][DIR_COUNT][ANIM_FRAMES] = {
    {{0, 0, 0}, {1, 1, 1}, {2, 2, 2}}, //sprites do jogador 1 (frente, costas e lado)
    {{5, 5, 5}, {6, 6, 6}, {7, 7, 7}}, //sprites do jogador 2 (frente, costas e lado)
};

static const uint8_t PAT_MORTE[2] = {3, 8}; //sprite do jogador morto
static const uint8_t PAT_BOMBA[2] = {4, 9}; //sprite da bomba dos jogadores
static const uint8_t PAT_CORACAO[2] = {15, 16}; //sprite dos corações
#define PAT_VIDA_ITEM 17 //sprite do item de vida extra
#define PAT_PAUSE_L 18 //sprite 1 do pause
#define PAT_PAUSE_R 19 //sprite 2 do pause
#define PAT_SETA 20 //sprite da seta
#define PAT_TROFEU 21 //sprite do troféu
#define PAT_CHUTE 27 //sprite do item de chutar bomba
static const uint8_t PAT_FOGUETES[3] = {22, 23, 24}; //fogos de artifício
static const uint8_t PAT_BOMBA_PULSO[2] = {25, 26}; //animação da pulsação da bomba

//explosão: possui ponta, extensão e meio
//seu desenho é separado em horizontal e vertical para criar o formato correto
#define PAT_EXPL_CENTRO 10 //meio da explosão
#define PAT_EXPL_LADO_H 11 //extensão horizontal
#define PAT_EXPL_PONTA_H 12 //ponta horizontal
#define PAT_EXPL_LADO_V 13 //extensão vertical
#define PAT_EXPL_PONTA_V 14 //ponta vertical

typedef struct { uint8_t pat, flip_h, flip_v; } Piece; //padrão do sprite e espelhamentos
enum { PART_MID = 0, PART_TIP = 1 }; //extensão (meio) e ponta do braço da explosão

//define o formato da explosão
static const Piece EXPL_CENTER = {PAT_EXPL_CENTRO, 0, 0};
static const Piece EXPL_ARM[4][2] = {
    {{PAT_EXPL_LADO_H, 0, 0}, {PAT_EXPL_PONTA_H, 0, 0}}, //direita
    {{PAT_EXPL_LADO_H, 0, 0}, {PAT_EXPL_PONTA_H, 1, 0}}, //esquerda
    {{PAT_EXPL_LADO_V, 0, 0}, {PAT_EXPL_PONTA_V, 0, 1}}, //baixo
    {{PAT_EXPL_LADO_V, 0, 0}, {PAT_EXPL_PONTA_V, 0, 0}}, //cima
};

//cores dos polígonos (utilizamos no início do projeto)
#define POLY_QUADRADO 5
#define COR_AMARELO 0xFC
#define COR_VERMELHO 0xE0
#define COR_VERDE 0x1C
#define COR_AZUL 0x03

//identifica qual tile 8x8 vai ser usado (definidos em tiles_data.h)
static inline uint8_t font_tile(char ch, int gold)
{ //a divisão resulta na quantidade de itens da tabela
    for (unsigned i = 0; i < sizeof FONT / sizeof FONT[0]; i++) //percorre a fonte
        if (FONT[i].ch == ch) //se achou o caractere
            return gold && FONT[i].gold ? FONT[i].gold : FONT[i].white; //retorna o tile dourado ou branco
    return TL_PLATE_FILL; //se não existe, preenche o painel
}

#endif