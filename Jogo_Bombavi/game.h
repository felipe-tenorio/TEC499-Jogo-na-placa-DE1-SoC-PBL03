#ifndef GAME_H
#define GAME_H //declara as regras lógicas da máquina de estados

#define GAME_FPS 30 //taxa de quadros, thread do jogo

//estados do jogo: abertura, menu inicial, jogo, pause, final (ba / vi / empate)
typedef enum {
    ST_ABERTURA = 0,
    ST_MENU,
    ST_JOGO,
    ST_PAUSE,
    ST_FIM_BA,
    ST_FIM_VI,
    ST_FIM_EMPATE
} GState;

void game_start_menu(void); //liga as telas abertura, menu, pause...
void game_init(void); //inicia a partida
void game_update(void); //thread do jogo que lê o teclado e atualiza o quadro
void game_draw(void); //dentro da thread, envia as alterações gráficas
int game_quit(void); //escolha de "sair"

//consultas do hud, estados, testes
GState game_state(void);
int game_lives(int player); //bahia = 0, vitória = 1, devolve as vidas do jogador
int game_time_left(void); //segundos
int game_intro_running(void); //introdução inicial do jogo
void game_set_seed(unsigned s); //sorteia o mapa, envia os segundos para main.c

#endif