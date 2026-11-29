//teclado usb via api nativa do linux linux/input.h
#ifndef INPUT_USB_H
#define INPUT_USB_H

#include "input.h"
#include <stdint.h>

int input_usb_init(void); //0 = ok
void input_usb_close(void); //fecha os fds dos event*
void input_usb_read(int timeout_ms); //thread de entrada: espera e lê eventos
void input_usb_poll(Input *in); //thread do jogo: não bloqueia; estado atual

//lógica de teclas (sem hardware)
void input_usb_key(uint32_t keycode, int pressed); //KEY_* + 1=press / 0=release
void input_usb_key_at(uint32_t keycode, int pressed, uint64_t t_ns); //com carimbo do kernel
void input_usb_apply(Input *in); //teclas -> Input
void input_usb_clear(void); //solta todas as teclas

#endif