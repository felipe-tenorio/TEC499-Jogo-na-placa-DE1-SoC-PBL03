//entrada do jogo somente pelo teclado usb da placa (evdev)
#include "input.h"
#include "input_usb.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int input_init(void)
{
    static int registered = 0; //atexit registrado só uma vez

    if (input_usb_init() < 0) {
        fprintf(stderr, "Falha ao iniciar o teclado (/dev/input).\n"
                        "  - Rode com sudo (ou coloque o usuario no grupo 'input')\n"
                        "  - Verifique: ls /dev/input/event*\n");
        return -1;
    }

    if (!registered) { //fecha o teclado mesmo se o programa sair por outro caminho
        atexit(input_close);
        registered = 1;
    }
    return 0;
}

void input_close(void)
{
    input_usb_close();
}

void input_pump(int timeout_ms) //roda na thread de entrada
{
    input_usb_read(timeout_ms); //espera e lê os eventos do teclado
}

void input_poll(Input *in)
{
    memset(in, 0, sizeof *in); //começa sem nenhuma tecla
    input_usb_poll(in);
}
