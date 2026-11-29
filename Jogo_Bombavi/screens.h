//telas fixas feitas de tiles: abertura, menu e fim de jogo
//cada tela é um mapa 40x30 de tiles, copia o mapa para uma matriz de trabalho, troca só o que muda em tempo de execução

#ifndef SCREENS_H
#define SCREENS_H

#include "screens_data.h" //ScreenId: SCR_TITLE, SCR_MENU, SCR_END_BA, SCR_END_VI, SCR_END_DRAW

#define MENU_PLAY 0 //JOGAR
#define MENU_EXIT 1 //SAIR

//abre a tela: copia o mapa, escreve o placar (ba x vi, 0..9) e força redesenho total
void screen_open(ScreenId id, int wins_ba, int wins_vi);
//reescreve um texto da tela (gold=1: versão dourada, p.ex. opção selecionada)
void screen_text(int row, int col, const char *txt, int gold);
void screen_tick(void); //chame 1x por quadro: faz "APERTE ENTER" piscar
void screen_draw(void); //envia só os tiles que mudaram

#endif