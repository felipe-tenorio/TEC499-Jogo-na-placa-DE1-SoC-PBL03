#ifndef COLLISION_H //regra única de colisão do jogo inteiro
#define COLLISION_H
//a colide com b, os retângulos se sobrepõem
#include <stdint.h>

typedef struct { int x, y, w, h; } Rect; //pixels, canto superior esquerdo

#define LAYER_P1 (1u << 0) //jogador 1
#define LAYER_P2 (1u << 1) //jogador 2
#define LAYER_PLAYERS (LAYER_P1 | LAYER_P2) //os dois jogadores
#define LAYER_ITEM (1u << 2) //itens
#define LAYER_ALL 0xFFFFFFFFu //todas as camadas

//1 se os retângulos se sobrepõem
static inline int rect_overlap(Rect a, Rect b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w &&
           a.y < b.y + b.h && b.y < a.y + a.h;
}

#endif