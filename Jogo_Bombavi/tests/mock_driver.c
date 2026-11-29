//mock_driver.c: substitui coproc_driver.s e input.c no pc (só para "make test")
//implementa a api do driver com as mesmas faixas do assembly e guarda o que estaria na tela
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "coproc_driver.h"
#include "input.h"
unsigned char screen[30][40]; int nsets; //tiles da tela e quantos SET_TILE foram enviados
struct {int en,x,y,pat,fh,fv;} spr[32]; struct {int en,x,y,tipo;} ply[4]; //estado dos sprites e polígonos
int ninvalid; //chamadas com parâmetro inválido (o jogo não deve fazer nenhuma)
static int fila; //modo fila ligado
//confere a faixa lo..hi como o driver: fora dela conta e devolve -6
#define FAIXA(v,lo,hi) do{ if((v)<(lo)||(v)>(hi)){ ninvalid++; printf("INVALIDO %s=%d\n",#v,(v)); return COPROC_ERR_INVALIDO; } }while(0)
int coproc_init(void){return 0;} void coproc_close(void){}
int coproc_status(void){return fila<<1;} int coproc_espera(void){return 0;}
int coproc_modo_fila(int on){fila=on;return 0;}
int coproc_ctrl(int cmd){FAIXA(cmd,1,7); return 0;}
int coproc_passo(void){return 0;} int coproc_fila_qtd(void){return 0;} int coproc_reset(int t){(void)t;return 0;}
//background
int coproc_bg_tile(int a,int l,int c,int t){FAIXA(a,0,2);FAIXA(l,0,29);FAIXA(c,0,39);FAIXA(t,0,255);
 if(a!=TILE_BOTH) printf("alvo?%d\n",a);
 screen[l][c]=(unsigned char)t; nsets++; return 0;}
int coproc_bg_carrega(int a,const uint8_t*m){FAIXA(a,0,2); if(!m){ ninvalid++; return COPROC_ERR_INVALIDO; }
 for(int i=0;i<1200;i++) coproc_bg_tile(a,i/40,i%40,m[i]);
 return 0;}
int coproc_bg_scroll(int x,int y){FAIXA(x,0,255);FAIXA(y,0,255);return 0;}
int coproc_bg_move(int dx,int dy){FAIXA(dx,-256,255);FAIXA(dy,-256,255);return 0;}
int coproc_bg_troca(void){return 0;}
//sprites
int coproc_spr_pos(int k,int x,int y){FAIXA(k,0,31);FAIXA(x,0,511);FAIXA(y,0,511); spr[k].x=x; spr[k].y=y; return 0;}
int coproc_spr_padrao(int k,int p){FAIXA(k,0,31);FAIXA(p,0,31); spr[k].pat=p; return 0;}
int coproc_spr_cfg(int k,int fh,int fv,int pri){FAIXA(k,0,31);FAIXA(pri,0,3); spr[k].en=1; spr[k].fh=fh!=0; spr[k].fv=fv!=0; return 0;}
int coproc_spr_mostra(int k,int x,int y,int p,int pri){FAIXA(k,0,31);FAIXA(x,0,511);FAIXA(y,0,511);FAIXA(p,0,31);FAIXA(pri,0,3);
 coproc_spr_padrao(k,p); coproc_spr_pos(k,x,y); return coproc_spr_cfg(k,0,0,pri);}
int coproc_spr_move(int k,int dx,int dy){FAIXA(k,0,31);FAIXA(dx,-256,255);FAIXA(dy,-256,255); spr[k].x=(spr[k].x+dx)&511; spr[k].y=(spr[k].y+dy)&511; return 0;}
int coproc_spr_esconde(int k){FAIXA(k,0,31); spr[k].en=0; return 0;}
//polígonos
int coproc_poly_desenha(int s,int t,int x,int y,int sz,int cor){FAIXA(s,0,3);FAIXA(t,0,5);FAIXA(x,-256,255);FAIXA(y,-256,255);FAIXA(sz,0,511);FAIXA(cor,0,255);
 ply[s].en=1; ply[s].tipo=t; ply[s].x=x; ply[s].y=y; return 0;}
int coproc_poly_move(int s,int dx,int dy){FAIXA(s,0,3);FAIXA(dx,-256,255);FAIXA(dy,-256,255); ply[s].x+=dx; ply[s].y+=dy; return 0;}
int coproc_poly_cor(int s,int c){FAIXA(s,0,3);FAIXA(c,0,255);return 0;}
int coproc_poly_tamanho(int s,int t){FAIXA(s,0,3);FAIXA(t,0,511);return 0;}
int coproc_poly_esconde(int s){FAIXA(s,0,3); ply[s].en=0; return 0;}
//camadas e quadro
int coproc_camadas(int b,int s,int p){(void)b;(void)s;(void)p;return 0;}
int coproc_prioridade(int s){(void)s;return 0;}
int coproc_quadro_fim(void){return 0;} int coproc_espera_vsync(void){return 0;}
int input_init(void){return 0;} void input_close(void){}
//teclado falso: o teste escreve em script e o jogo lê uma vez
Input script; void input_poll(Input*in){*in=script; memset(&script,0,sizeof script);}
