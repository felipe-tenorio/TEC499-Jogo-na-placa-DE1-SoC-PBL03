//fase desenhada como matriz de blocos (15 linhas x20 colunas)
#include "level.h"
#include "assets.h"

#include <stdio.h>
#include <string.h>

#define BLOCK_PERCENT 60 //chance de um "?" virar bloco destrutível

typedef struct { char ch; int metatile; uint32_t block; } LegendEntry; //caractere, metatile e bloqueio

//tradução de cada caractere do desenho para o mapa
static const LegendEntry LEGEND[] = {
    {'.', MT_GRAMA, 0}, //grama livre
    {'#', MT_PAREDE, LAYER_ALL}, //parede bloqueia todos
    {'+', MT_BLOCO, LAYER_ALL}, //bloco bloqueia todos
    {'H', MT_HUD, LAYER_ALL}, //faixa do hud bloqueia todos
};

static const char *const LEVEL_1[MAP_ROWS] = {
    "HHHHHHHHHHHHHHHHHHHH", //HUD contendo vida e o tempo 
    "HHHHHHHHHHHHHHHHHHHH",
    "####################",
    "#1.????????????????#",
    "#.#?#?#?#?#?#?#?#??#",
    "#??????????????????#",
    "#?#?#?#?#?#?#?#?#??#",
    "#??????????????????#",
    "#?#?#?#?#?#?#?#?#??#",
    "#??????????????????#",
    "#?#?#?#?#?#?#?#?#??#",
    "#??????????????????#",
    "#?#?#?#?#?#?#?#?#?.#",
    "#????????????????.2#",
    "####################",
};

static unsigned rng; //semente do sorteio dos blocos
//gerador aleatório
static unsigned next_rand(void)
{
    rng = rng * 1103515245u + 12345u;
    return (rng >> 16) & 0x7FFF;
}

int level_load(LevelInfo *info, unsigned seed)
{
    int found = 0, bad = 0; //found, bit 0 = achou "1", bit 1 = achou "2"

    rng = seed;
    map_clear(); //começa tudo grama

    for (int r = 0; r < MAP_ROWS; r++) {
        if (strlen(LEVEL_1[r]) != MAP_COLS) { //linha com tamanho errado
            fprintf(stderr, "[level] linha %d tem %d colunas (esperado %d)\n",
                    r, (int)strlen(LEVEL_1[r]), MAP_COLS);
            return -1;
        }
        for (int c = 0; c < MAP_COLS; c++) {
            char ch = LEVEL_1[r][c];
            int known = 0; //1 = caractere está na LEGEND

            if (ch == '?') //sorteia bloco ou grama
                ch = (int)(next_rand() % 100) < BLOCK_PERCENT ? '+' : '.';

            for (size_t k = 0; k < sizeof LEGEND / sizeof LEGEND[0]; k++) {
                if (LEGEND[k].ch == ch) {
                    map_set(r, c, LEGEND[k].metatile, LEGEND[k].block);
                    known = 1;
                    break;
                }
            }
            if (known)
                continue;

            switch (ch) { //caracteres especiais, grama + algo
            case '1': info->spawn[0] = (LevelPos){r, c}; found |= 1; break;
            case '2': info->spawn[1] = (LevelPos){r, c}; found |= 2; break;
            default:
                if (!bad++) //avisa só o primeiro erro
                    fprintf(stderr, "[level] caractere '%c' (linha %d, coluna %d) nao esta na LEGEND\n",
                            ch, r, c);
                break;
            }
        }
    }
    return found == 3 ? 0 : -1; //precisa ter os dois inícios
}