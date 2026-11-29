//test_input.c: mapeamento do teclado (input_usb.c) e medição de latência (perf.c)
#include <stdio.h>
#include <string.h>
#include <linux/input.h>
#include "input.h"
#include "input_usb.h"
#include "perf.h"
static int fails; //quantidade de falhas
//imprime ok ou FALHOU para cada verificação
#define CHECK(c,msg) do{ if(!(c)){printf("  FALHOU: %s\n",msg);fails++;} else printf("  ok: %s\n",msg);}while(0)
//aperta e solta uma tecla e devolve o Input gerado
static Input tap(unsigned code){ Input in; memset(&in,0,sizeof in); input_usb_key(code,1); input_usb_apply(&in); input_usb_key(code,0); return in; }
//1 se nenhuma ação foi gerada
static int empty(Input in){ Input z; memset(&z,0,sizeof z); return memcmp(&in,&z,sizeof z)==0; }
int main(void){
  perf_init();
  printf("[teclas]\n");
  CHECK(empty(tap(KEY_Q)),"Q nao faz mais nada (sair = SAIR no menu)");
  CHECK(tap(KEY_V).kick1==1,"V = chute do BA");
  CHECK(tap(KEY_RIGHTSHIFT).kick2==1&&tap(KEY_LEFTSHIFT).kick2==1,"Shift (direito ou esquerdo) = chute do VI");
  CHECK(tap(KEY_B).bomb1&&tap(KEY_ENTER).bomb2&&tap(KEY_P).pause,"B, Enter e P continuam iguais");
  Input a=tap(KEY_D), b=tap(KEY_LEFT);
  CHECK(a.dx1==1&&b.dx2==-1,"movimento D / seta esquerda");
  printf("\n[latencia: tecla -> logica medida pelo perf]\n");
  uint32_t id0 = perf_tick_id();
  perf_tick_begin();
  input_usb_key(KEY_W,1); Input in; memset(&in,0,sizeof in); input_usb_apply(&in);
  perf_tick_end(); input_usb_key(KEY_W,0);
  CHECK(perf_tick_id()==id0+1,"contador de quadros de logica");
  perf_frame_shown(perf_tick_id());
  printf("\n%s (%d falhas)\n",fails?"HA FALHAS":"TUDO OK",fails);
  return fails;}
