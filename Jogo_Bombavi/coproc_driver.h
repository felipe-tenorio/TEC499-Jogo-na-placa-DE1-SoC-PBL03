#ifndef COPROC_DRIVER_H //api do driver do coprocessador gráfico (implementada em coproc_driver.s)
#define COPROC_DRIVER_H
//única porta da aplicação para o hardware: a aplicação não conhece a isa,
//só chama estas funções; o assembly monta e envia as instruções
//convenção aapcs: argumentos em r0-r3 (5º e 6º na pilha), retorno em r0
//a api não é reentrante
//documentação completa: API_Driver_Coprocessador.pdf

#include <stdint.h>

//retornos (todas as funções int)
#define COPROC_OK 0
#define COPROC_ERR_FIFO_CHEIA (-1) //fifo cheia por 2 s (modo fila ligado?)
#define COPROC_ERR_TIMEOUT (-2) //instrução não terminou em 2 s
#define COPROC_ERR_HALT (-3) //coprocessador em HALT: use coproc_reset
#define COPROC_ERR_NAO_INIT (-4) //coproc_init() não foi chamado
#define COPROC_ERR_HW (-5) //.sof gravado não tem o comando CTRL
#define COPROC_ERR_INVALIDO (-6) //parâmetro fora da faixa: nada é enviado
//-1, -2 e -3 ficam guardados: as funções de envio devolvem o mesmo erro
//sem tocar no hardware até coproc_reset() (o jogo não trava 2 s por chamada)

//bits de coproc_status()
#define COPROC_ST_BUSY (1u << 0) //executando instrução
#define COPROC_ST_MODO_FILA (1u << 1) //1 = fifo só acumula
#define COPROC_ST_FIFO_FULL (1u << 2) //fifo cheia
#define COPROC_ST_FIFO_EMPTY (1u << 3) //fifo vazia
#define COPROC_ST_VSYNC (1u << 4) //sincronismo vertical
#define COPROC_ST_HALT (1u << 5) //coprocessador parado
#define COPROC_ST_BG_FRENTE (1u << 6) //0 = tilemap a na tela, 1 = b
#define COPROC_ST_FB_FRENTE (1u << 7) //0 = frame buffer a na tela, 1 = b

//comandos de coproc_ctrl (não entram na fifo, valem na hora)
#define COPROC_CTRL_FILA_ON 1
#define COPROC_CTRL_FILA_OFF 2
#define COPROC_CTRL_PASSO 3
#define COPROC_CTRL_RESET_ISA 4
#define COPROC_CTRL_RESET_TOTAL 5
#define COPROC_CTRL_VER_QTD 6
#define COPROC_CTRL_VER_STATUS 7

//limites do hardware (restrições dos parâmetros)
#define SCREEN_W 320 //largura da tela
#define SCREEN_H 240 //altura da tela
#define SPRITE_SZ 16 //sprite 16x16
#define MAX_SPRITES 32 //sprites do hardware (idx 0..31)
#define MAX_POLYS 4 //polígonos do hardware (slot 0..3)
#define MAX_PADROES 32 //padrões de sprite (0..31)
#define TILE_PX 8 //tile 8x8
#define TILE_COLS (SCREEN_W / TILE_PX) //40 colunas de tiles
#define TILE_ROWS (SCREEN_H / TILE_PX) //30 linhas de tiles

//alvos do tilemap (coproc_bg_tile / coproc_bg_carrega)
#define TILE_HIDDEN 0 //tilemap que não está na tela
#define TILE_VISIBLE 1 //tilemap que está na tela
#define TILE_BOTH 2 //escreve nos dois

//tipos de polígono
#define POLY_RETANGULO 0
#define POLY_TRI_RETANGULO 1
#define POLY_ISOSCELES_CIMA 2
#define POLY_ISOSCELES_BAIXO 3
#define POLY_ESCALENO 4
#define POLY_QUADRADO 5

//inicialização e controle
int coproc_init(void); //abre /dev/mem (sudo), confere o .sof, reset total
void coproc_close(void); //desfaz o mapeamento
int coproc_status(void); //pio_status 0..255 ou -4
int coproc_espera(void); //espera fifo vazia e busy = 0
int coproc_reset(int total); //0: só isa; ≠0: + gráficos e estado padrão
int coproc_ctrl(int cmd); //comando CTRL 1..7
int coproc_modo_fila(int on); //1: fifo só acumula; 0: executa
int coproc_passo(void); //executa 1 instrução da fila e espera
int coproc_fila_qtd(void); //instruções na fifo (0..32)

//recursos: tilemap inteiro (40x30, índice = linha*40 + coluna)
int coproc_bg_carrega(int alvo, const uint8_t *mapa);

//background
int coproc_bg_tile(int alvo, int linha, int coluna, int tile); //1 tile
int coproc_bg_scroll(int x, int y); //scroll absoluto 0..255
int coproc_bg_move(int dx, int dy); //scroll relativo -256..255
int coproc_bg_troca(void); //tilemap a <-> b (na vsync)

//sprites
int coproc_spr_mostra(int idx, int x, int y, int padrao, int prioridade); //liga, sem espelho
int coproc_spr_pos(int idx, int x, int y); //posição 0..511
int coproc_spr_move(int idx, int dx, int dy); //relativo -256..255
int coproc_spr_padrao(int idx, int padrao); //padrão 0..31
int coproc_spr_cfg(int idx, int flip_h, int flip_v, int prioridade); //liga + espelho + prioridade
int coproc_spr_esconde(int idx);

//polígonos
int coproc_poly_desenha(int slot, int tipo, int x, int y, int tamanho, int cor);
int coproc_poly_move(int slot, int dx, int dy); //relativo -256..255
int coproc_poly_cor(int slot, int cor); //cor rrrgggbb
int coproc_poly_tamanho(int slot, int tamanho); //0..511
int coproc_poly_esconde(int slot);

//camadas e prioridade
int coproc_camadas(int bg, int spr, int poly); //≠0 = ligada
int coproc_prioridade(int sprite_sobre_poly); //≠0: sprite > polígono

//controle de quadro
int coproc_quadro_fim(void); //SWAP_FB: volta com o quadro novo na tela
int coproc_espera_vsync(void); //WAIT_VS: espera a próxima vsync

#endif
