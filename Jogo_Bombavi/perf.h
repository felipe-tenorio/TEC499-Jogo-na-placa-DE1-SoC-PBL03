//medição de desempenho do jogo (latência de comandos, ups e fps)
//ups: atualizações da lógica por segundo (thread do jogo)
//fps: quadros mostrados no vga por segundo (SWAP_FB)
//latência de comando, em duas etapas: entrada lógica e entrada de tela
#ifndef PERF_H
#define PERF_H

#include <stdint.h>

#define PERF_REQ_UPS 30 //mínimo de atualizações de lógica por segundo
#define PERF_REQ_LAT_MS 100 //máximo de latência entrada -> tela

void perf_init(void); //zera as medições
uint64_t perf_now_ns(void); //CLOCK_MONOTONIC em ns

void perf_key_event(uint64_t t_ns); //t_ns = 0: usa o instante atual
void perf_key_consumed(void); //a lógica leu a tecla

void perf_tick_begin(void); //começo do quadro de lógica
void perf_tick_end(void); //fim do quadro de lógica
uint32_t perf_tick_id(void); //quadros de lógica concluídos

void perf_frame_shown(uint32_t drawn_tick_id); //quadro apareceu no vga

int perf_ups(void); //último valor medido (inteiro)
int perf_fps(void);
void perf_report(void); //imprime a cada 1 s
int perf_summary(void); //0 = requisitos atendidos

#endif