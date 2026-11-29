#ifndef INPUT_H
#define INPUT_H //entrada do jogo, estado das teclas de cada quadro

typedef struct {
    int dx1, dy1, bomb1; //jogador 1 (w, a, s, d, b)
    int dx2, dy2, bomb2; //jogador 2 (setas, enter)
    int kick1, kick2; //tecla v e tecla shift
    int pause; //tecla p
} Input;

int input_init(void); //abre o teclado, 0 = ok
void input_close(void); //fecha os dispositivos
void input_pump(int timeout_ms); //thread de entrada
void input_poll(Input *in); //thread do jogo com estado do teclado

#endif