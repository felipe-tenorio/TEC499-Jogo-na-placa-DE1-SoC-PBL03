//test_logic.c: regras: sprites novos, hud, vidas, bomba, explosão, itens, tempo, encolhimento
#include <stdio.h>
#include <string.h>
#include "input.h"
#include "game.h"
#include "coproc_driver.h"
#include "object.h"
#include "map.h"
#include "assets.h"
extern unsigned char screen[30][40]; extern int nsets, ninvalid; extern Input script;
extern struct {int en,x,y,pat,fh,fv;} spr[32]; extern struct {int en,x,y,tipo;} ply[4];
static int fails; //quantidade de falhas
//imprime ok ou FALHOU para cada verificação
#define CHECK(c,msg) do{ if(!(c)){printf("  FALHOU: %s\n",msg);fails++;} else printf("  ok: %s\n",msg);}while(0)
//roda n quadros (lógica + desenho)
static void frames(int n){while(n--){game_update();game_draw();}}
//jogador 1 anda um quadro
static void press(int dx,int dy){script.dx1=dx;script.dy1=dy;frames(1);}
//procura um sprite ligado com o padrão na posição
static int find(int pat,int x,int y){for(int k=0;k<32;k++) if(spr[k].en&&spr[k].pat==pat&&spr[k].x==x&&spr[k].y==y) return k; return -1;}
//quantos sprites ligados têm o padrão
static int count(int pat){int n=0;for(int k=0;k<32;k++) n+=spr[k].en&&spr[k].pat==pat; return n;}
//1 se o relógio do hud mostra o texto t (ex.: "03:00")
static int hud_is(const char*t){for(int i=0;t[i];i++){int k=t[i]==':'?10:t[i]-'0'; if(screen[1][HUD_TIME_COL+i]!=BIGDIGIT_TOP[k]||screen[2][HUD_TIME_COL+i]!=BIGDIGIT_BOT[k]) return 0;} return 1;}
#define WALL_T METATILE[MT_PAREDE][0] //primeiro tile da parede
#define BORDER_T METATILE[MT_BORDA][0] //primeiro tile da borda
#define CELL(r,c) (c)*16,(r)*16 //célula -> pixels (x, y)

int main(void){
  coproc_init(); game_set_seed(1); game_init(); game_draw();
  printf("[inicio da partida]\n");
  CHECK(nsets==1200,"1o desenho envia os 1200 tiles");
  CHECK(spr[0].en&&spr[0].x==16&&spr[0].y==48&&spr[0].pat==0,"BA (P1) em (3,1) com sprite 0 (frente)");
  CHECK(spr[1].en&&spr[1].x==288&&spr[1].y==208&&spr[1].pat==5,"VI (P2) em (13,18) com sprite 5 (frente)");
  CHECK(count(15)==3&&count(16)==3,"3 coracoes de cada (sprites 15 e 16)");
  CHECK(find(15,8,8)>=0&&find(16,296,8)>=0,"coracoes BA no canto esquerdo, VI no direito");
  CHECK(hud_is("03:00"),"HUD mostra 03:00 (digitos grandes 8x16) no centro superior");
  CHECK(game_lives(0)==3&&game_lives(1)==3,"3 vidas cada");

  CHECK(screen[4][0]==BORDER_T&&screen[6][0]==BORDER_T,"borda da arena desenhada como muro");
  CHECK(screen[6][4]==METATILE[MT_GRAMA_B_SOMBRA][0]||screen[6][4]==METATILE[MT_GRAMA_SOMBRA][0]||screen[6][4]==METATILE[MT_BLOCO][0],"grama sob o muro tem sombra");
  printf("\n[tempo]\n");
  frames(30); CHECK(hud_is("02:59"),"1 s depois: 02:59");

  printf("\n[movimento e animacao com os sprites novos]\n");
  game_init(); game_draw();
  press(1,0); CHECK(spr[0].x==20&&spr[0].pat==2&&!spr[0].fh,"direita: sprite 2 (lado) sem espelho");
  press(-1,0); CHECK(spr[0].pat==2&&spr[0].fh,"esquerda: sprite 2 espelhado");
  press(0,-1); CHECK(spr[0].pat==1,"cima: sprite 1 (costas)");
  script.dy2=-1; frames(1); CHECK(spr[1].pat==6,"VI costas: sprite 6");
  script.dx2=-1; frames(1); CHECK(spr[1].pat==7&&spr[1].fh,"VI lado esquerdo: sprite 7 espelhado");

  printf("\n[bomba, explosao e perda de vida]\n");
  game_init(); game_draw();
  script.bomb1=1; frames(1);
  CHECK(find(4,CELL(3,1))>=0,"bomba do BA = sprite 4");
  frames(8); CHECK(find(25,CELL(3,1))>=0||find(4,CELL(3,1))>=0,"bomba pulsando (4 <-> 25)");
  { int seen=0; for(int i=0;i<10;i++){frames(1); if(find(25,CELL(3,1))>=0) seen=1;} CHECK(seen,"quadro 25 (bomba pulsando) aparece"); }
  script.bomb1=1; frames(1);
  CHECK(count(4)==1,"so 1 bomba por jogador");
  frames(70);
  CHECK(find(10,CELL(3,1))>=0,"centro da explosao = sprite 10");
  int k=find(12,CELL(3,2)); CHECK(k>=0&&!spr[k].fh,"ponta direita = sprite 12 sem espelho");
  k=find(14,CELL(4,1)); CHECK(k>=0&&spr[k].fv,"ponta de baixo = sprite 14 com flip vertical");
  CHECK(spr[0].pat==3,"BA atingido mostra o RIP (sprite 3)");
  CHECK(game_lives(0)==2&&count(15)==2,"BA perdeu 1 vida: 2 coracoes");
  frames(70);
  CHECK(spr[0].en&&spr[0].x==16&&spr[0].y==48&&spr[0].pat==0,"nova rodada: BA de volta ao inicio");
  CHECK(game_lives(0)==2&&game_lives(1)==3,"vidas mantidas entre rodadas");
  CHECK(hud_is("03:00"),"tempo reiniciou na nova rodada");

  printf("\n[itens: fogo extra (alcance 2) e vida extra]\n");
  game_init(); game_draw();
  map_set(3,2,MT_ITEM_FOGO,0); map_set(3,3,MT_GRAMA,0); map_set(3,4,MT_GRAMA,0); map_set(3,5,MT_GRAMA,0); frames(1);
  CHECK(screen[6][4]==METATILE[MT_ITEM_FOGO][0],"item fogo extra desenhado com seus tiles");
  for(int i=0;i<4;i++) press(1,0);
  CHECK(screen[6][4]==METATILE[MT_GRAMA_B_SOMBRA][0],"pegou o item: virou grama (com sombra do muro)");
  script.bomb1=1; frames(1);
  obj_set_pos(0,CELL(12,18)); frames(1);
  frames(88);
  CHECK(find(11,CELL(3,3))>=0&&find(12,CELL(3,4))>=0,"alcance 2: meio H (11) + ponta H (12)");
  CHECK(find(13,CELL(4,2))<0,"para baixo e pilar: sem fogo");
  frames(30);
  //perde 1 vida e pega vida extra
  game_init(); game_draw();
  script.bomb1=1; frames(92); frames(70);
  CHECK(game_lives(0)==2,"BA com 2 vidas");
  map_set(3,2,MT_ITEM_VIDA,0); frames(1);
  CHECK(screen[6][4]==METATILE[MT_ITEM_VIDA][0],"item vida extra desenhado com seus tiles");
  for(int i=0;i<4;i++) press(1,0);
  CHECK(game_lives(0)==3&&count(15)==3,"vida extra: 3 vidas (maximo)");

  printf("\n[encolhimento a cada 30 s]\n");
  game_init(); game_draw();
  frames(30*30-1); CHECK(screen[6][10]!=WALL_T,"(antes de 2:30 ainda sem anel)");
  frames(1);
  CHECK(hud_is("02:30"),"02:30");
  CHECK(screen[6][10]==WALL_T&&screen[2*13][2*10]==WALL_T&&screen[2*8][2*1]==WALL_T,"anel 1 de paredes '#' (linhas 3/13, colunas 1/18)");
  CHECK(game_lives(0)==2&&game_lives(1)==2,"jogadores no anel foram esmagados (-1 vida cada)");

  printf("\n[tempo esgotado com vidas iguais = empate -> nova partida]\n");
  game_init(); game_draw();
  obj_set_pos(0,CELL(8,7)); obj_set_pos(1,CELL(8,13));
  map_set(8,7,MT_GRAMA,0); map_set(8,13,MT_GRAMA,0); frames(1);
  frames(180*30-1);
  CHECK(hud_is("00:00"),"cronometro parou em 00:00");
  CHECK(screen[2*7][2*7]==WALL_T&&screen[2*8][2*5]==WALL_T&&screen[2*8][2*14]==WALL_T,"5 aneis: sobra so o centro");
  CHECK(game_lives(0)==3&&game_lives(1)==3,"no centro ninguem foi esmagado");
  frames(65);
  CHECK(hud_is("03:00")&&spr[0].x==16,"empate (sem telas) -> nova partida");

  printf("\n[poder CHUTE: V (BA) chuta a bola ate o VI]\n");
  game_init(); game_draw();
  CHECK(count(27)==0,"sem o poder: chuteira do HUD escondida");
  script.bomb1=1; frames(1); script.kick1=1; frames(1);
  CHECK(find(4,CELL(3,1))>=0||find(25,CELL(3,1))>=0,"sem o poder: V nao chuta (bola continua no lugar)");
  frames(160); //explode, ba perde vida, nova rodada
  game_init(); game_draw();
  map_set(3,2,MT_ITEM_CHUTE,0); frames(1);
  CHECK(screen[6][4]==METATILE[MT_ITEM_CHUTE][0],"item chute desenhado (tiles 252..255)");
  for(int i=0;i<4;i++) press(1,0);
  CHECK(count(27)==1&&find(27,92,8)>=0,"pegou o chute: chuteira (sprite 27) aparece no HUD do BA");
  script.bomb1=1; frames(1);
  int bx=-1; for(int k=0;k<32;k++) if(spr[k].en&&(spr[k].pat==4||spr[k].pat==25)) bx=k;
  int x0=spr[bx].x, y0=spr[bx].y;
  script.kick1=1; frames(1);
  frames(4); CHECK(spr[bx].y<y0+ (208-48)*5/12 && spr[bx].x>x0,"bola voando em arco na direcao do VI");
  frames(8);
  CHECK(spr[bx].x==288&&spr[bx].y==208,"bola pousou na casa do VI (13,18)");
  frames(90);
  CHECK(game_lives(1)==2&&game_lives(0)==3,"explodiu no VI: VI perde 1 vida, BA intacto");
  frames(70);
  CHECK(count(27)==0,"nova rodada: poder de chute volta a zero");

  printf("\n[chances dos poderes: fogo 8%%, vida 4%%, chute 10%%]\n");
  { extern int dbg_item_counts(int*,int*,int*,int*);
    long nf=0,nl=0,nk=0,nb=0;
    for(int sd=0; sd<300; sd++){ int f,l,k,b; game_set_seed(1000+sd); game_init(); dbg_item_counts(&f,&l,&k,&b); nf+=f; nl+=l; nk+=k; nb+=b; }
    double pf=100.0*nf/nb, pl_=100.0*nl/nb, pk=100.0*nk/nb;
    printf("  (blocos %ld: fogo %.1f%% vida %.1f%% chute %.1f%%)\n", nb, pf, pl_, pk);
    CHECK(pf>7&&pf<9,"fogo extra ~8%"); CHECK(pl_>3.3&&pl_<4.7,"vida extra ~4%"); CHECK(pk>9&&pk<11,"chute ~10%"); }

  CHECK(ninvalid==0,"nenhum parametro invalido enviado ao driver");
  printf("\n%s (%d falhas)\n",fails?"HA FALHAS":"TUDO OK",fails);
  return fails;}
