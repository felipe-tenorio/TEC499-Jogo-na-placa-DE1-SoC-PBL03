//objetos em pixels sprites e polígonos com hitbox e colisão
//só este módulo (obj_draw) e map/screens falam com o hardware, sempre pela api do driver
#ifndef OBJECT_H
#define OBJECT_H

#include <stdint.h>
#include "collision.h" //camadas

typedef enum { OBJ_FREE = 0, OBJ_SPRITE, OBJ_POLY } ObjKind; //livre, sprite ou polígono

typedef struct {
    ObjKind kind; //tipo do objeto
    int x, y; //canto superior esquerdo, em pixels
    int hx, hy, hw, hh; //hitbox relativa a (x, y)
    uint32_t layer; //o que eu sou
    uint32_t mask; //o que eu detecto em obj_touching
    uint32_t solid; //camadas que eu bloqueio em obj_move
    int snap; //ajuda de quina em px (0 = desligada)
    int visible; //1 = aparece na tela
    //sprite
    int pattern, priority; //padrão do desenho e camada (0..3)
    int flip_h, flip_v; //espelhamento horizontal / vertical
    //polígono
    int tipo, size; //formato e tamanho
    uint8_t cor; //cor rrrgggbb
    //interno
    int slot; //índice do sprite/polígono no hardware
    unsigned dirty; //o que mudou e precisa ser enviado
} Obj;

#define OBJ_NONE (-1) //id inválido
#define OBJ_BLOCKED_X 1 //obj_move parou no eixo x
#define OBJ_BLOCKED_Y 2 //obj_move parou no eixo y

void obj_init(void); //apaga todos (use ao iniciar a rodada)
int obj_sprite(int x, int y, int pattern, int priority); //id ou OBJ_NONE
int obj_poly(int tipo, int x, int y, int size, uint8_t cor); //id ou OBJ_NONE
void obj_free(int id); //some da tela e libera o slot
Obj *obj_get(int id); //acesso direto aos campos

void obj_set_hitbox(int id, int hx, int hy, int hw, int hh);
void obj_set_layer(int id, uint32_t layer, uint32_t mask);
void obj_set_solid(int id, uint32_t solid);
void obj_set_pos(int id, int x, int y); //teletransporta, sem colisão
void obj_set_pattern(int id, int pattern); //sprite
void obj_set_flip(int id, int flip_h, int flip_v); //sprite: espelha
void obj_set_color(int id, uint8_t cor); //polígono
void obj_set_visible(int id, int visible);
void obj_set_priority(int id, int priority); //sprite: camada 0..3

//anda dx,dy pixel a pixel (eixo x depois y), parando ao encostar em célula
//do mapa ou objeto sólido, retorna OBJ_BLOCKED_X / OBJ_BLOCKED_Y (ou 0)
int obj_move(int id, int dx, int dy);

Rect obj_hitbox(int id); //hitbox em coordenadas de tela
int obj_overlap(int a, int b); //1 se as hitboxes se sobrepõem
//preenche out[] com os objetos cuja camada está em 'mask' e que tocam 'id'
int obj_touching(int id, uint32_t mask, int *out, int max);

void obj_draw(void); //envia ao hardware o que mudou

#endif