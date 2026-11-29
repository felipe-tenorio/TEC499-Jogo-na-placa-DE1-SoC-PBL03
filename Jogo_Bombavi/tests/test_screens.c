//test_screens.c: máquina de estados: abertura -> menu -> jogo (animação) -> pause -> fim
#include <stdio.h>
#include <string.h>
#include "input.h"
#include "game.h"
#include "coproc_driver.h"
#include "object.h"
#include "map.h"
#include "assets.h"
#include "screens.h"
extern unsigned char screen[30][40]; extern int nsets, ninvalid; extern Input script;
extern struct {int en,x,y,pat,fh,fv;} spr[32];
static int fails; //quantidade de falhas
//imprime ok ou FALHOU para cada verificação
#define CHECK(c,msg) do{ if(!(c)){printf("  FALHOU: %s\n",msg);fails++;} else printf("  ok: %s\n",msg);}while(0)
//roda n quadros (lógica + desenho)
static void frames(int n){ while(n--){ game_update(); game_draw(); } }
//procura um sprite ligado com o padrão
static int find(int pat){for(int k=0;k<32;k++) if(spr[k].en&&spr[k].pat==pat) return k; return -1;}
//quantos sprites ligados têm o padrão
static int count(int pat){int n=0;for(int k=0;k<32;k++) n+=spr[k].en&&spr[k].pat==pat; return n;}
//1 se o texto t (branco) está na tela em (r, c)
static int text_at(int r,int c,const char*t){for(int i=0;t[i];i++) if(screen[r][c+i]!=font_tile(t[i],0)) return 0; return 1;}
//aperta enter (jogador 2) por um quadro
static void enter(void){ script.bomb2=1; frames(1); }

int main(void){
  coproc_init(); game_set_seed(7);
  game_start_menu(); game_draw();

  printf("[ABERTURA]\n");
  CHECK(game_state()==ST_ABERTURA,"estado inicial = ABERTURA");
  CHECK(screen[TITLE_BLINK_ROW][TITLE_BLINK_COL]==font_tile('A',0),"'APERTE ENTER' visivel");
  CHECK(count(PAT_BOMBA[0])+count(PAT_BOMBA_PULSO[0])==1,"bomba animada ao lado do APERTE ENTER");
  { int fw=0; for(int i=0;i<60;i++){frames(1); if(count(10)) fw=1;} CHECK(fw,"fogos de artificio no ceu (explosao)"); }

  printf("\n[MENU]\n");
  enter();
  CHECK(game_state()==ST_MENU,"Enter -> MENU");
  CHECK(screen[MENU_CURSOR0_ROW][MENU_OPT_COL]==font_tile('J',1)&&text_at(MENU_CURSOR1_ROW,MENU_OPT_COL,"SAIR"),"botoes JOGAR (dourado = selecionado) e SAIR");
  int a=find(PAT_SETA); CHECK(a>=0&&spr[a].y==MENU_CURSOR0_ROW*8-4,"seta (sprite 20) em JOGAR");
  script.dy1=1; frames(1); CHECK(spr[a].y==MENU_CURSOR1_ROW*8-4&&screen[MENU_CURSOR1_ROW][MENU_OPT_COL]==font_tile('S',1)&&screen[MENU_CURSOR0_ROW][MENU_OPT_COL]==font_tile('J',0),"S (P1) -> seta e dourado em SAIR");
  script.dy2=-1; frames(1); CHECK(spr[a].y==MENU_CURSOR0_ROW*8-4,"seta cima (P2) -> volta a JOGAR");

  printf("\n[JOGAR: animacao de bombas]\n");
  script.bomb1=1; frames(1);
  CHECK(game_state()==ST_JOGO&&game_intro_running(),"B confirma: JOGO com animacao");
  CHECK(screen[1][HUD_TIME_COL]==BIGDIGIT_TOP[0]&&screen[2][HUD_TIME_COL+1]==BIGDIGIT_BOT[3],"HUD 03:00 (digitos grandes)");
  frames(6); CHECK(count(4)+count(9)>=1,"bombas aparecendo na tela");
  frames(40); CHECK(count(10)==4,"4 explosoes (centro = sprite 10)");
  int t0=game_time_left(); script.dx1=1; frames(5);
  CHECK(game_time_left()==t0&&spr[0].x==16,"durante a animacao: tempo parado e ninguem anda");
  frames(30); CHECK(!game_intro_running()&&count(10)==0,"animacao terminou");
  script.dx1=1; frames(1); CHECK(spr[0].x==20,"agora o BA anda");
  unsigned char before[30][40]; memcpy(before,screen,sizeof before);

  printf("\n[PAUSE]\n");
  script.pause=1; frames(1);
  CHECK(game_state()==ST_PAUSE,"P -> PAUSE");
  CHECK(screen[15][16]==font_tile('C',1)&&text_at(17,16,"SAIR"),"botoes CONTINUAR (dourado) e SAIR");
  CHECK(find(PAT_PAUSE_L)>=0&&find(PAT_PAUSE_R)>=0&&find(PAT_SETA)>=0,"'PAUSE!' (sprites 18/19) e seta");
  int x0=spr[0].x, t1=game_time_left();
  script.dx1=1; frames(60);
  CHECK(spr[0].x==x0&&game_time_left()==t1,"tela congelada: tempo e jogador parados");
  script.bomb1=1; frames(1);
  CHECK(game_state()==ST_JOGO&&screen[15][16]==before[15][16],"CONTINUAR: volta ao jogo e o painel some");
  CHECK(find(PAT_PAUSE_L)<0&&find(PAT_SETA)<0,"sprites do pause liberados");
  script.pause=1; frames(1); script.pause=1; frames(1);
  CHECK(game_state()==ST_JOGO,"P de novo tambem continua");
  script.pause=1; frames(1); script.dy2=1; frames(1); script.bomb2=1; frames(1);
  CHECK(game_state()==ST_MENU,"PAUSE -> SAIR -> MENU");

  printf("\n[FIM: VI vence (BA chega a 0 vidas)]\n");
  script.bomb1=1; frames(1); frames(80); //JOGAR + animação
  for(int i=0;i<3;i++){ script.bomb1=1; frames(1); frames(160); }
  CHECK(game_state()==ST_FIM_VI,"BA com 0 vidas -> tela FIM (VI ganha)");
  CHECK(screen[END_SCORE_ROW][END_SCORE_COL_VI]==font_tile('1',0),"placar VI = 1");
  CHECK(count(PAT_TROFEU)==1&&count(PAT_MORTE[0])==1,"trofeu sobre o VI e RIP do BA");
  frames(30); CHECK(count(22)+count(23)+count(24)>=4,"confete caindo");
  enter(); CHECK(game_state()==ST_MENU,"clique -> MENU (reinicio)");

  printf("\n[FIM: tempo esgotado, mais vida vence (BA)]\n");
  script.bomb1=1; frames(1); frames(80);
  unsigned char m1[30][40]; memcpy(m1,screen,sizeof m1);
  obj_set_pos(0,7*16,8*16); map_set(8,7,MT_GRAMA,0); frames(30*30+2); //vi esmagado em 2:30
  CHECK(game_lives(1)==2&&game_lives(0)==3,"VI esmagado pela parede: 2 vidas");
  frames(70);
  int diff=0; for(int r=6;r<28;r++) for(int c=2;c<38;c++) diff+=screen[r][c]!=m1[r][c];
  CHECK(diff>0,"nova rodada com blocos em outros lugares");
  obj_set_pos(0,7*16,8*16); obj_set_pos(1,13*16,8*16); map_set(8,7,MT_GRAMA,0); map_set(8,13,MT_GRAMA,0);
  frames(180*30+70);
  CHECK(game_state()==ST_FIM_BA,"00:00 com BA 3 x 2 VI -> FIM (BA ganha)");
  enter();

  printf("\n[FIM: empate]\n");
  script.bomb1=1; frames(1); frames(80);
  frames(30*30+75); //os dois esmagados juntos, 3 vezes
  frames(30*30+75); frames(30*30+75);
  CHECK(game_state()==ST_FIM_EMPATE,"os dois chegam a 0 juntos -> FIM (empate)");
  enter();

  printf("\n[SAIR no menu]\n");
  script.dy1=1; frames(1); script.bomb1=1; frames(1);
  CHECK(game_quit(),"SAIR encerra o jogo");

  CHECK(ninvalid==0,"nenhum parametro invalido enviado ao driver");
  printf("\n%s (%d falhas)\n", fails?"FALHOU":"TUDO OK", fails);
  return fails;
}
