//carrega a fase em texto para a grade do mapa
#ifndef LEVEL_H
#define LEVEL_H

#include "map.h"
//cada "?" do desenho vira bloco destrutível ou grama, sorteado com a seed
typedef struct { int row, col; } LevelPos; //posição na grade (linha, coluna)

typedef struct {
    LevelPos spawn[2]; //posição inicial de cada jogador
} LevelInfo;

//preenche o mapa (terreno + bloqueios) e devolve os spawns
int level_load(LevelInfo *info, unsigned seed);

#endif