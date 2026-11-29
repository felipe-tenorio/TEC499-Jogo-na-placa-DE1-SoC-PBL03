#include "game.h"
#include "assets.h"
#include "collision.h"
#include "coproc_driver.h"
#include "input.h"
#include "level.h"
#include "map.h"
#include "object.h"
#include "screens.h"
#include "perf.h"

#include <stdio.h>
#include <string.h>

//constantes da lógica do jogo
#define NPLAYERS 2 //2 jogadores
#define STEP 4 //pixels por passo
#define PAVIO 90 //cerca de 3s para bomba explodir
#define EXPLOSAO 20 //frames que o fogo fica na célula
#define ALCANCE 1 //alcance da explosão (3x3)
#define MAX_ALCANCE 2 //alcance máximo com fogo extra (5x5)
#define INI_VIDAS 3 //quantidade de vida
#define MAX_VIDAS 3 //máximo de vida
#define CHANCE_FOGO 8 //8% de um bloco esconder fogo extra
#define CHANCE_VIDA 4 //4% de um bloco esconder vida extra
#define CHANCE_CHUTE 10 //10% de um bloco esconder o poder de chute
#define CHUTE_FRAMES 12 //duração do voo da bola chutada
#define CHUTE_ARC 20 //altura do arco do chute (pixels)
#define PERF_ROW (TILE_ROWS - 1) //"UPS nn FPS nn": canto inferior esquerdo (define as linhas)
#define ROUND_SECONDS 180 //03:00 por rodada
#define ENCOLHER_SECS 30 //encolhe a cada 30 s
#define MAX_ENCOLHER 5 //máximo de encolhimento do mapa
#define RESTART_DELAY 60 //cerca de 2 segundos mostrando a morte do jogador
#define ROUND_FRAMES (ROUND_SECONDS * GAME_FPS) //duração da rodada em frames
#define ENCOLHER_FRAMES (ENCOLHER_SECS * GAME_FPS) //intervalo de encolhimento em frames

//hitbox do jogador: 12x12 dentro do sprite 16x16
#define PL_HX 2 //deslocamento x da hitbox
#define PL_HY 2 //deslocamento y da hitbox
#define PL_HW 12 //largura da hitbox
#define PL_HH 12 //altura da hitbox
#define PL_SNAP 6 //ajuda de quina em pixels (facilita virar nos corredores)

//animação de andar
#define ANIM_SPEED 4 //frames entre trocas do passo
#define WALK_HOLD 4 //segurando a tecla

//hud criado com os tiles e o relógio
#define HUD_WARN_SECS 10 //relógio pisca nos últimos 10 s
#define HUD_ENCOLHER_WARN (3 * GAME_FPS) //pisca 3s antes de cada encolhimento
#define HEART_Y 8 //altura dos corações no hud
#define HEART_GAP 18 //distância entre os corações

//animação de abertura da partida (bombas aparecem e explodem e somem)
#define INTRO_LEN 75 //duração total em frames
#define INTRO_BOMBS 4 //quantidade de bombas da animação
#define INTRO_EXPLODE 45 //frame em que as bombas explodem
#define INTRO_CLEAR 65 //frame em que a explosão some

//painel do pause definido em tiles
#define PZ_R0 11 //linha superior do painel
#define PZ_R1 19 //linha inferior do painel
#define PZ_C0 12 //coluna esquerda do painel
#define PZ_C1 27 //coluna direita do painel
#define PZ_OPT0_ROW 15 //opção 0 = CONTINUAR
#define PZ_OPT1_ROW 17 //opção 1 = SAIR
#define PZ_TEXT_COL 16 //coluna onde começa o texto das opções

//itens dropados ao quebrar blocos
enum { ITEM_NONE = 0, ITEM_VIDA, ITEM_FOGO, ITEM_CHUTE };
//resultados para análise de estado
enum { RES_DRAW = 0, RES_BA = 1, RES_VI = 2 };

//estado
typedef struct {
    int obj; //id do sprite (object.h)
    int vivo; //0 = atingido nesta rodada (morto)
    int vidas; //corações do jogador
    int alcance; //alcance da bomba
    int hit; //atingido no quadro
    int dir, flip, walk, tick, step; //direção, espelhamento e controle da animação
    int chute; //= 1, tem o poder de chutar durante a rodada
    int coracao[MAX_VIDAS]; //sprites de vida do hud
    int bota; //sprite da chuteira no hud
} Player;

typedef struct {
    int ativada; //estado da bomba
    int row, col; //sua posição na matriz (linha e coluna)
    int timer; //frames restantes do pavio
    int alcance; //alcance da bomba
    uint32_t pass; //camadas que ainda podem atravessar
    int obj; //id do sprite da bomba
    int voo; //frames de voo restantes (chute); 0 = no chão
    int fx0, fy0, fx1, fy1; //origem e destino do voo (pixels)
} Bomb;

static Player pl[NPLAYERS];
static Bomb bomb[NPLAYERS]; //1 bomba por jogador
static uint8_t bombmap[MAP_ROWS][MAP_COLS]; //0 = nada, p+1 = bomba do jogador p
static uint8_t fogo[MAP_ROWS][MAP_COLS]; //frames de fogo restantes
static int16_t fogo_obj[MAP_ROWS][MAP_COLS]; //sprite de fogo de cada célula
static uint8_t escondido[MAP_ROWS][MAP_COLS]; //item escondido embaixo do bloco
static LevelInfo lvl; //posições iniciais dos jogadores
static int wins[NPLAYERS]; //placar de partidas (menu/fim)
static int round_over, over_timer, time_up; //rodada terminada, atraso até a próxima, tempo esgotado
static int time_left; //tempo até 00:00
static int encolher_level; //encolher o mapa
static int intro_timer; //tempo da animação de introdução
static int intro_obj[INTRO_BOMBS][5]; //objetos para animação (bomba, explosão)
static int quit_flag; //1 = jogador escolheu sair
static int first_draw = 1; //mostra os controles só na primeira partida
static unsigned seed = 12345u; //mapa

static GState state = ST_JOGO; //sem telas = direto no jogo (testes)
static int screens_on; //1 = telas de abertura, menu e fim ligadas
static int menu_sel, menu_arrow = OBJ_NONE; //opção do menu e sprite da seta
static int pause_sel, pause_obj[3]; //opção do pause e sprites (pause e seta)
static int pause_escondido[MAX_SPRITES], n_pause_escondido; //sprites escondidos atrás do painel

static const int DIR_R[4] = {0, 0, 1, -1}; //deslocamento de linha: direita, esquerda, baixo, cima
static const int DIR_C[4] = {1, -1, 0, 0}; //deslocamento de coluna: direita, esquerda, baixo, cima
static const uint32_t PLAYER_LAYER[NPLAYERS] = {LAYER_P1, LAYER_P2}; //jogadores e camadas

//rodadas são calculadas aqui (gerador pseudoaleatório)
static unsigned rnd(void)
{
    seed = seed * 1103515245u + 12345u;
    return (seed >> 16) & 0x7FFF;
}

static void new_round(void);
static void goto_end(int result); //muda para tela de resultado
static void goto_menu(void); //muda para o menu inicial

//responsável pelo hud do timer, vidas, e itens na parte superior da tela
static void hud_time(void)
{
    int s = (time_left + GAME_FPS - 1) / GAME_FPS; //converte frames em segundos
    //separa o tempo em minutos e segundos
    int m = s / 60;
    int segundosRestantes = s % 60;
    //separa cada dígito do relógio
    int d[5];
    d[0] = m / 10; //dezena dos minutos
    d[1] = m % 10; //unidade dos minutos
    d[2] = 10; //representa ":"
    d[3] = segundosRestantes / 10; //dezena dos segundos
    d[4] = segundosRestantes % 10; //unidade dos segundos

    //o relógio pisca nos últimos segundos e pouco antes de cada encolhimento
    int encolher = time_left % ENCOLHER_FRAMES; //calcula quantos frames faltam para encolher
    int warn = (s <= HUD_WARN_SECS && time_left > 0) || //verifica se falta 10 segundos ou menos para acabar
               (encolher_level < MAX_ENCOLHER && time_left > ENCOLHER_FRAMES / 2 && //verifica se o mapa vai encolher
                encolher > 0 && encolher <= HUD_ENCOLHER_WARN);
    int off = warn && ((time_left / 8) & 1); //alterna entre 0 e 1 de 8 em 8 frames

    for (int i = 0; i < 5; i++) { //percorre os 5 dígitos do relógio
        int k = off ? 11 : d[i]; //11 = apagado
        map_set_tile_override(1, HUD_TIME_COL + i, BIGDIGIT_TOP[k]); //atualiza a parte superior do dígito
        map_set_tile_override(2, HUD_TIME_COL + i, BIGDIGIT_BOT[k]); //atualiza a parte inferior do dígito
    }
}

//redesenha os tiles do hud, utilizado para o tempo e os demais tiles
static void hud_redraw(void)
{
    map_clear_tile_overrides(); //limpa os tiles superiores do hud
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < TILE_COLS; c++)
            map_set_tile_override(r, c, HUD_MAP[r][c]); //define os tiles superiores do hud novamente
    hud_time();
}

//define os corações no hud
static void hud_coracao(void)
{
    for (int p = 0; p < NPLAYERS; p++)
        for (int i = 0; i < MAX_VIDAS; i++)
            obj_set_visible(pl[p].coracao[i], i < pl[p].vidas); //mostra só as vidas que restam
}

//define o item de chutar bombas no hud
static void hud_botas(void)
{
    for (int p = 0; p < NPLAYERS; p++)
        obj_set_visible(pl[p].bota, pl[p].chute); //chuteira aparece só com o poder
}

//adiciona vida extra e a bota no hud
static void criar_coracao(void)
{
    for (int i = 0; i < MAX_VIDAS; i++) {
        pl[0].coracao[i] = obj_sprite(8 + i * HEART_GAP, HEART_Y, PAT_CORACAO[0], 0); //coração do bahia
        pl[1].coracao[i] = obj_sprite(SCREEN_W - 24 - i * HEART_GAP, HEART_Y, PAT_CORACAO[1], 0); //coração do vitória
    }
    hud_coracao();
    //chuteira ao lado dos escudos, aparece quando o jogador tem o item de chute
    pl[0].bota = obj_sprite(92, HEART_Y, PAT_CHUTE, 0);
    pl[1].bota = obj_sprite(SCREEN_W - 108, HEART_Y, PAT_CHUTE, 0);
    hud_botas();
}

//lógica das bombas e explosões
static void detonar(int b);

//não deixa o fogo passar pelas limitações da matriz
static int limita_fogo(int r, int c)
{
    int m = map_get(r, c); //recebe a matriz
    return !map_in(r, c) || m == MT_PAREDE || m == MT_HUD; //só pode ser fogo se não for a parede ou o hud
}

//define cada bloco do fogo na explosão
static void set_fogo(int r, int c, Piece pc)
{
    if (fogo[r][c] == 0 || fogo_obj[r][c] == OBJ_NONE) //verifica se não existe fogo ativo ou sprite
        //(int16_t) converte o id retornado para inteiro de 16
        fogo_obj[r][c] = (int16_t)obj_sprite(c * CELL_PX, r * CELL_PX, pc.pat, 3); //pc.pat indica o padrão de sprite do fogo

    obj_set_pattern(fogo_obj[r][c], pc.pat); //define o padrão gráfico do sprite do fogo
    obj_set_flip(fogo_obj[r][c], pc.flip_h, pc.flip_v); //define os espelhamentos dos sprites

    //explosão em cadeia
    fogo[r][c] = EXPLOSAO;
    if (bombmap[r][c]) //verifica se existe alguma bomba na mesma célula
        detonar(bombmap[r][c] - 1); //se existir detona a bomba imediatamente
        //bombmap guarda o jogador como p+1, por isso o -1
}

//ao quebrar o bloco, revela o item escondido, ou vira grama
static void bloco_destruido(int r, int c)
{
    int item = escondido[r][c]; //recebe o item que está na matriz
    escondido[r][c] = ITEM_NONE; //remove o item da matriz, pois já explodiu

    //atualiza a célula do mapa de acordo com o item que estava escondido
    map_set(r, c, item == ITEM_VIDA ? MT_ITEM_VIDA : item == ITEM_FOGO ? MT_ITEM_FOGO :
                  item == ITEM_CHUTE ? MT_ITEM_CHUTE : MT_GRAMA, 0);
    //0 é passado para map_set como configuração de bloqueio/camadas da célula
}

//detona uma bomba e espalha a explosão pelo mapa
static void detonar(int b)
{
    if (!bomb[b].ativada) //só é possível utilizar a função se a bomba estiver ativada
        return;

    //posição da bomba
    int r0 = bomb[b].row;
    int c0 = bomb[b].col;

    bomb[b].ativada = 0; //desativa a bomba
    bombmap[r0][c0] = 0; //remove a bomba da matriz de bombas

    map_set_block(r0, c0, 0); //remove o bloqueio de célula da bomba
    obj_free(bomb[b].obj); //libera o sprite da bomba
    set_fogo(r0, c0, EXPL_CENTER); //cria o fogo no centro da explosão

    for (int d = 0; d < 4; d++) { //percorre as direções da explosão
        int n = 0; //contagem de células na direção
        int rr[MAX_ALCANCE], cc[MAX_ALCANCE]; //vetores que armazenam as linhas e colunas da explosão

        //percorre as células na direção atual
        for (int i = 1; i <= bomb[b].alcance && n < MAX_ALCANCE; i++) {
            //calcula a linha e coluna da célula atingida
            int r = r0 + DIR_R[d] * i;
            int c = c0 + DIR_C[d] * i;

            if (limita_fogo(r, c)) //interrompe a direção
                break;
            //armazena a posição atingida
            rr[n] = r;
            cc[n] = c;
            n++; //incrementa o número de células atingidas

            //verifica se a célula contém um bloco destrutível
            if (map_get(r, c) == MT_BLOCO) {
                bloco_destruido(r, c); //destrói o bloco
                break;
            }
        }
        //percorre todas as células na direção e cria os sprites de fogo
        for (int k = 0; k < n; k++)
            //se for a última célula utiliza a ponta da explosão (PART_TIP)
            //o meio usa PART_MID
            set_fogo(rr[k], cc[k],
                     EXPL_ARM[d][k == n - 1 ? PART_TIP : PART_MID]);
    }
}

//coloca uma bomba na célula onde o jogador está
static void coloca_bomba(int p)
{
    //verifica se o jogador está morto ou sua bomba já foi ativada
    if (!pl[p].vivo || bomb[p].ativada)
        return;

    Rect hb = obj_hitbox(pl[p].obj); //recebe a hitbox do jogador
    int r = (hb.y + hb.h / 2) / CELL_PX; //calcula a linha do centro da hitbox
    int c = (hb.x + hb.w / 2) / CELL_PX; //calcula a coluna do centro da hitbox

    //verifica se já existe uma bomba ou parede na célula
    if (bombmap[r][c] || map_get(r, c) == MT_PAREDE)
        return;

    //cria uma máscara de permissões de passagem
    uint32_t pass = 0;
    for (int q = 0; q < NPLAYERS; q++) //percorre todos os jogadores
        //verifica se está vivo e se sua hitbox ocupa a célula
        if (pl[q].vivo && rect_overlap(obj_hitbox(pl[q].obj), map_cell_rect(r, c)))
            pass |= PLAYER_LAYER[q]; //adiciona a camada da máscara de passagem do jogador
    //cria o sprite da bomba
    int id = obj_sprite(c * CELL_PX, r * CELL_PX, PAT_BOMBA[p], 1); //id guarda o identificador do objeto criado
    //inicializa a bomba
    bomb[p] = (Bomb){
        1, //ativada
        r, //linha
        c, //coluna
        PAVIO, //tempo até explodir
        pl[p].alcance, //alcance da explosão
        pass, //quem ainda pode atravessar
        id, //sprite
        0, 0, 0, 0, 0}; //relacionados ao voo da bomba
    //registra a bomba na matriz do mapa
    bombmap[r][c] = (uint8_t)(p + 1);
    map_set_block(r, c, LAYER_PLAYERS & ~pass); //atualiza o bloqueio da célula
}

//chute: a bola voa em arco até a casa do adversário

//devolve a célula (linha e coluna) do centro da hitbox do jogador
static void player_cell(int p, int *r, int *c)
{
    Rect hb = obj_hitbox(pl[p].obj);
    *r = (hb.y + hb.h / 2) / CELL_PX;
    *c = (hb.x + hb.w / 2) / CELL_PX;
}

//verifica se a bomba pode pousar na célula (dentro da arena, sem parede, bloco ou outra bomba)
static int free_cell(int r, int c)
{
    int m = map_get(r, c);
    return map_in(r, c) && r >= 3 && m != MT_PAREDE && m != MT_BLOCO && m != MT_HUD && !bombmap[r][c];
}

//jogador p chuta uma bomba próxima na direção do adversário
static void chutar(int p)
{
    int o = 1 - p, r, c, tr, tc, b = -1; //o = adversário, b = bomba escolhida
    if (!pl[p].chute || !pl[o].vivo) //precisa do poder e de um adversário vivo
        return;

    //a bola na casa do jogador ou ao lado (de preferência a dele)
    player_cell(p, &r, &c);
    static const int NR[5] = {0, 0, 0, 1, -1}, NC[5] = {0, 1, -1, 0, 0}; //própria célula e as 4 vizinhas
    for (int k = 0; k < 5 && b != p; k++) {
        int rr = r + NR[k], cc = c + NC[k];
        if (map_in(rr, cc) && bombmap[rr][cc]) {
            int q = bombmap[rr][cc] - 1; //dono da bomba encontrada
            if (b < 0 || q == p) b = q; //prefere a própria bomba
        }
    }
    if (b < 0) //nenhuma bomba por perto
        return;

    player_cell(o, &tr, &tc); //destino: onde o adversário está
    if (tr == bomb[b].row && tc == bomb[b].col) //bomba já está no adversário
        return;

    bombmap[bomb[b].row][bomb[b].col] = 0; //sai do chão
    map_set_block(bomb[b].row, bomb[b].col, 0); //libera a célula de origem
    bomb[b].fx0 = bomb[b].col * CELL_PX; bomb[b].fy0 = bomb[b].row * CELL_PX; //origem do voo
    bomb[b].fx1 = tc * CELL_PX; bomb[b].fy1 = tr * CELL_PX; //destino do voo
    bomb[b].row = tr; bomb[b].col = tc;
    bomb[b].voo = CHUTE_FRAMES; //começa o voo
    bomb[b].pass = 0;
    obj_set_priority(bomb[b].obj, 3); //voa por cima de tudo
    printf("[game] P%d CHUTOU a bola na direcao de P%d\n", p + 1, o + 1);
}

//pouso: se a casa estiver ocupada, vai para uma vizinha livre
static void land(int b)
{
    int r = bomb[b].row, c = bomb[b].col;
    if (!free_cell(r, c)) {
        static const int NR[4] = {0, 0, 1, -1}, NC[4] = {1, -1, 0, 0}; //4 vizinhas
        int ok = 0;
        for (int k = 0; k < 4 && !ok; k++)
            if (free_cell(r + NR[k], c + NC[k])) { r += NR[k]; c += NC[k]; ok = 1; }
        if (!ok) { //sem lugar: some (esmagada)
            bomb[b].ativada = 0;
            obj_free(bomb[b].obj);
            return;
        }
    }
    bomb[b].row = r; bomb[b].col = c;
    obj_set_pos(bomb[b].obj, c * CELL_PX, r * CELL_PX); //alinha a bomba à grade
    obj_set_priority(bomb[b].obj, 1); //volta para a camada normal
    uint32_t pass = 0; //quem está em cima da célula pode sair dela
    for (int q = 0; q < NPLAYERS; q++)
        if (pl[q].vivo && rect_overlap(obj_hitbox(pl[q].obj), map_cell_rect(r, c)))
            pass |= PLAYER_LAYER[q];
    bomb[b].pass = pass;
    bombmap[r][c] = (uint8_t)(b + 1); //registra a bomba no novo lugar
    map_set_block(r, c, LAYER_PLAYERS & ~pass);
    if (fogo[r][c]) //caiu no fogo: explode
        detonar(b);
}

//atualiza as bombas: voo do chute, passe livre, animação do pulso e pavio
static void update_bombs(void)
{
    for (int b = 0; b < NPLAYERS; b++) {
        if (!bomb[b].ativada)
            continue;
        if (bomb[b].voo > 0) { //em voo: pavio parado
            int t = CHUTE_FRAMES - --bomb[b].voo; //1..CHUTE_FRAMES
            int x = bomb[b].fx0 + (bomb[b].fx1 - bomb[b].fx0) * t / CHUTE_FRAMES; //interpolação em x
            int y = bomb[b].fy0 + (bomb[b].fy1 - bomb[b].fy0) * t / CHUTE_FRAMES; //interpolação em y
            y -= 4 * CHUTE_ARC * t * (CHUTE_FRAMES - t) / (CHUTE_FRAMES * CHUTE_FRAMES); //arco (parábola)
            obj_set_pos(bomb[b].obj, x, y < 0 ? 0 : y);
            obj_set_pattern(bomb[b].obj, (t / 2) & 1 ? PAT_BOMBA_PULSO[b] : PAT_BOMBA[b]); //girando
            if (bomb[b].voo == 0) //fim do voo
                land(b);
            continue;
        }
        for (int q = 0; q < NPLAYERS; q++) {
            //o jogador que saiu de cima da bomba perde o passe livre
            if ((bomb[b].pass & PLAYER_LAYER[q]) &&
                (!pl[q].vivo ||
                 !rect_overlap(obj_hitbox(pl[q].obj), map_cell_rect(bomb[b].row, bomb[b].col)))) {
                bomb[b].pass &= ~PLAYER_LAYER[q];
                map_set_block(bomb[b].row, bomb[b].col, LAYER_PLAYERS & ~bomb[b].pass);
            }
        }
        //"respira": troca de quadro a cada 8 frames, mais rápido perto de explodir
        int per = bomb[b].timer < PAVIO / 3 ? 3 : 8;
        obj_set_pattern(bomb[b].obj, ((PAVIO - bomb[b].timer) / per) & 1 ? PAT_BOMBA_PULSO[b] : PAT_BOMBA[b]);
        if (--bomb[b].timer <= 0) //acabou o pavio
            detonar(b);
    }
}

//animação do fogo após explosão (aparece e desaparece)
static void update_fogo(void)
{
    for (int r = 0; r < MAP_ROWS; r++)
        for (int c = 0; c < MAP_COLS; c++)
            if (fogo[r][c] && --fogo[r][c] == 0) { //fogo acabou: libera o sprite
                obj_free(fogo_obj[r][c]);
                fogo_obj[r][c] = OBJ_NONE;
            } else if (fogo[r][c] && fogo[r][c] <= 6) {
                obj_set_visible(fogo_obj[r][c], fogo[r][c] & 2); //some piscando
            }
}

//encolhimento do mapa (a cada 30 s)

//transforma a célula em parede e esmaga o que estiver nela
static void wall_cell(int r, int c)
{
    if (map_get(r, c) == MT_PAREDE) //já é parede
        return;
    map_set(r, c, MT_PAREDE, LAYER_ALL);
    escondido[r][c] = ITEM_NONE;
    if (bombmap[r][c]) { //bomba esmagada: some sem explodir
        int b = bombmap[r][c] - 1;
        bomb[b].ativada = 0;
        obj_free(bomb[b].obj);
        bombmap[r][c] = 0;
    }
    if (fogo[r][c]) { //apaga o fogo da célula
        fogo[r][c] = 0;
        obj_free(fogo_obj[r][c]);
        fogo_obj[r][c] = OBJ_NONE;
    }
    for (int p = 0; p < NPLAYERS; p++) //quem estava ali é esmagado
        if (pl[p].vivo && rect_overlap(obj_hitbox(pl[p].obj), map_cell_rect(r, c)))
            pl[p].hit = 1;
}

//anel k (1..MAX_ENCOLHER): a arena é linhas 3..13, colunas 1..18
static void encolher(int k)
{
    int r0 = 2 + k, r1 = MAP_ROWS - 1 - k, c0 = k, c1 = MAP_COLS - 1 - k; //limites do anel
    for (int r = r0; r <= r1; r++)
        for (int c = c0; c <= c1; c++)
            if (r == r0 || r == r1 || c == c0 || c == c1) //só a borda do anel
                wall_cell(r, c);
    printf("[game] mapa encolheu (%d/%d)\n", k, MAX_ENCOLHER);
}

//jogadores e itens

//cria o jogador p na posição inicial da fase
static void criar_player(int p)
{
    int x = lvl.spawn[p].col * CELL_PX; //coluna inicial do jogador no mapa
    int y = lvl.spawn[p].row * CELL_PX; //linha inicial do jogador no mapa

    pl[p].obj = obj_sprite(x, y, JOGADOR_PAT[p][DIR_BAIXO][0], 2); //cria o sprite do jogador
    obj_set_hitbox(pl[p].obj, PL_HX, PL_HY, PL_HW, PL_HH); //define a hitbox do jogador e os deslocamentos
    obj_set_layer(pl[p].obj, PLAYER_LAYER[p], 0); //configura a camada de colisão do jogador
    obj_get(pl[p].obj)->snap = PL_SNAP; //liga a ajuda de quina
    pl[p].vivo = 1; //marca como vivo
    pl[p].hit = 0; //não atingido
    pl[p].alcance = ALCANCE; //alcance inicial da explosão das bombas
    pl[p].chute = 0; //sem habilidade de chute
    pl[p].dir = DIR_BAIXO; //direção inicial, para baixo
    pl[p].flip = pl[p].walk = pl[p].tick = pl[p].step = 0; //variáveis para animação do jogador
}

//animação do jogador
static void animate(int p, int dx, int dy, int moved)
{
    Player *q = &pl[p];
    int frame = 0; //0 = parado

    if (dx) { //andando na horizontal: sprite de lado, espelhado para a esquerda
        q->dir = DIR_LADO; q->flip = dx < 0;
    }
    else if (dy) { q->dir = dy > 0 ? DIR_BAIXO : DIR_CIMA; q->flip = 0; } //andando na vertical

    if (moved) //andou neste quadro
        q->walk = WALK_HOLD;

    if (q->walk > 0) { //alterna os dois quadros de passo
        q->walk--;
        if (++q->tick >= ANIM_SPEED) { q->tick = 0; q->step ^= 1; }
        frame = 1 + q->step;
    } else { //parado: volta ao primeiro quadro
        q->tick = 0;
        q->step = 0;
    }

    obj_set_pattern(q->obj, JOGADOR_PAT[p][q->dir][frame]);
    obj_set_flip(q->obj, q->flip, 0);
}

//itens ficam no chão como tiles (sem limite de quantidade)
static void pick_items(void)
{
    for (int p = 0; p < NPLAYERS; p++) {
        if (!pl[p].vivo)
            continue;
        Rect hb = obj_hitbox(pl[p].obj);
        int r = (hb.y + hb.h / 2) / CELL_PX, c = (hb.x + hb.w / 2) / CELL_PX; //célula do centro do jogador
        int m = map_get(r, c);
        if (m == MT_ITEM_VIDA) { //vida extra (até o máximo)
            if (pl[p].vidas < MAX_VIDAS) pl[p].vidas++;
            hud_coracao();
            map_set(r, c, MT_GRAMA, 0);
            printf("[game] P%d pegou VIDA EXTRA (%d vidas)\n", p + 1, pl[p].vidas);
        } else if (m == MT_ITEM_FOGO) { //aumenta o alcance da bomba
            if (pl[p].alcance < MAX_ALCANCE) pl[p].alcance++;
            map_set(r, c, MT_GRAMA, 0);
            printf("[game] P%d pegou FOGO EXTRA (alcance %d)\n", p + 1, pl[p].alcance);
        } else if (m == MT_ITEM_CHUTE) { //ganha o poder de chute
            pl[p].chute = 1;
            hud_botas();
            map_set(r, c, MT_GRAMA, 0);
            printf("[game] P%d pegou o CHUTE (%s)\n", p + 1, p == 0 ? "tecla V" : "tecla Shift");
        }
    }
}

//marca como atingido o jogador cuja hitbox toca alguma célula com fogo
static void check_fogo_hits(void)
{
    for (int p = 0; p < NPLAYERS; p++) {
        if (!pl[p].vivo)
            continue;
        int r0, c0, r1, c1;
        map_rect_cells(obj_hitbox(pl[p].obj), &r0, &c0, &r1, &c1); //células cobertas pela hitbox
        for (int r = r0; r <= r1; r++)
            for (int c = c0; c <= c1; c++)
                if (fogo[r][c])
                    pl[p].hit = 1;
    }
}

//quem foi atingido perde 1 vida e a rodada acaba
static void apply_hits(void)
{
    int any = 0; //alguém foi atingido
    for (int p = 0; p < NPLAYERS; p++) {
        if (!pl[p].hit || !pl[p].vivo)
            continue;
        pl[p].hit = 0;
        pl[p].vivo = 0;
        if (pl[p].vidas > 0) pl[p].vidas--;
        obj_set_pattern(pl[p].obj, PAT_MORTE[p]); //sprite do jogador morto
        obj_set_flip(pl[p].obj, 0, 0);
        printf("[game] P%d perdeu uma vida (resta %d)\n", p + 1, pl[p].vidas);
        any = 1;
    }
    if (any) { //encerra a rodada depois de um atraso
        hud_coracao();
        round_over = 1;
        over_timer = RESTART_DELAY;
    }
}

//compara as vidas: quem tem mais vence
static int match_result(void)
{
    int a = pl[0].vidas, b = pl[1].vidas;
    return a > b ? RES_BA : b > a ? RES_VI : RES_DRAW;
}

//fim do atraso da rodada: próxima rodada ou fim da partida
static void end_of_round(void)
{
    int result = -1; //-1 = a partida continua

    if (time_up)
        result = match_result(); //mais vida vence
    else if (pl[0].vidas == 0 || pl[1].vidas == 0)
        result = match_result(); //0 x 0 = empate

    if (result < 0) {
        new_round();
        return;
    }
    printf("[game] FIM: %s\n", result == RES_BA ? "BA venceu" : result == RES_VI ? "VI venceu" : "empate");
    if (screens_on) { //atualiza o placar e mostra a tela final
        if (result == RES_BA) wins[0]++;
        if (result == RES_VI) wins[1]++;
        goto_end(result);
    } else {
        game_init(); //testes: nova partida sozinha
    }
}

//rodada e partida

//reinicia o mapa, as bombas, o fogo e os jogadores
static void new_round(void)
{
    round_over = over_timer = time_up = 0;
    time_left = ROUND_FRAMES;
    encolher_level = 0;
    intro_timer = 0;

    if (level_load(&lvl, rnd() * 7919u + rnd()) < 0) //blocos em lugares novos
        fprintf(stderr, "[game] fase sem posicao '1' ou '2'\n");

    //itens escondidos sob os blocos destrutíveis
    for (int r = 0; r < MAP_ROWS; r++)
        for (int c = 0; c < MAP_COLS; c++) {
            escondido[r][c] = ITEM_NONE;
            if (map_get(r, c) == MT_BLOCO) {
                int x = (int)(rnd() % 100); //sorteio de 0 a 99
                escondido[r][c] = x < CHANCE_FOGO ? ITEM_FOGO
                             : x < CHANCE_FOGO + CHANCE_VIDA ? ITEM_VIDA
                             : x < CHANCE_FOGO + CHANCE_VIDA + CHANCE_CHUTE ? ITEM_CHUTE : ITEM_NONE;
            }
        }

    memset(bombmap, 0, sizeof bombmap); //sem bombas
    memset(fogo, 0, sizeof fogo); //sem fogo
    for (int r = 0; r < MAP_ROWS; r++)
        for (int c = 0; c < MAP_COLS; c++)
            fogo_obj[r][c] = OBJ_NONE;
    memset(bomb, 0, sizeof bomb);

    obj_init(); //apaga todos os sprites
    for (int p = 0; p < NPLAYERS; p++)
        criar_player(p);
    criar_coracao();
    hud_redraw();
    printf("[game] Nova rodada  vidas BA %d x %d VI\n", pl[0].vidas, pl[1].vidas);
}

//começa uma partida nova com todas as vidas
void game_init(void)
{
    for (int p = 0; p < NPLAYERS; p++)
        pl[p].vidas = INI_VIDAS;
    state = ST_JOGO;
    new_round();
    if (first_draw) { //mostra os controles uma vez
        printf("[game] P1(BA): W/A/S/D + B (V chuta)   P2(VI): setas + Enter (Shift chuta)   P: pause\n");
        first_draw = 0;
    }
}

//animação de abertura: bombas aparecem e explodem (só visual)
static const LevelPos INTRO_CELL[INTRO_BOMBS] = {{5, 5}, {5, 13}, {11, 5}, {11, 13}};

//avança um quadro da animação de abertura
static void intro_step(void)
{
    int t = INTRO_LEN - intro_timer; //frames desde o início

    for (int i = 0; i < INTRO_BOMBS; i++) {
        int r = INTRO_CELL[i].row, c = INTRO_CELL[i].col;
        if (t == 4 + i * 8) { //coloca a bomba
            intro_obj[i][0] = obj_sprite(c * CELL_PX, r * CELL_PX, PAT_BOMBA[i & 1], 1);
            for (int k = 1; k < 5; k++) intro_obj[i][k] = OBJ_NONE;
        }
        if (t == INTRO_EXPLODE) { //explode (cruz)
            obj_set_pattern(intro_obj[i][0], EXPL_CENTER.pat);
            obj_set_flip(intro_obj[i][0], 0, 0);
            for (int d = 0; d < 4; d++) {
                int rr = r + DIR_R[d], cc = c + DIR_C[d];
                if (limita_fogo(rr, cc)) continue;
                Piece pc = EXPL_ARM[d][PART_TIP];
                intro_obj[i][d + 1] = obj_sprite(cc * CELL_PX, rr * CELL_PX, pc.pat, 3);
                obj_set_flip(intro_obj[i][d + 1], pc.flip_h, pc.flip_v);
            }
        }
        if (t == INTRO_CLEAR) //apaga a explosão
            for (int k = 0; k < 5; k++) { obj_free(intro_obj[i][k]); intro_obj[i][k] = OBJ_NONE; }
    }
    if (--intro_timer == 0) //fim da animação: a partida começa
        printf("[game] VALENDO!\n");
}

//pause

static int fx_tick; //relógio das animações de tela

//posiciona a seta do pause (balançando) e destaca a opção escolhida
static void pause_arrow(void)
{
    int bob = ((fx_tick / 8) & 1) * 2; //balanço de 2 pixels
    obj_set_pos(pause_obj[2], (PZ_C0 + 1) * TILE_PX + bob, (pause_sel ? PZ_OPT1_ROW : PZ_OPT0_ROW) * TILE_PX - 4);
    map_text_gold(PZ_OPT0_ROW, PZ_TEXT_COL, "CONTINUAR", pause_sel == 0);
    map_text_gold(PZ_OPT1_ROW, PZ_TEXT_COL, "SAIR", pause_sel == 1);
}

//abre o painel do pause por cima do jogo
static void pause_open(void)
{
    state = ST_PAUSE;
    pause_sel = 0;

    //"congela" a tela: só esconde os sprites que ficariam sobre o painel
    Rect panel = {PZ_C0 * TILE_PX, PZ_R0 * TILE_PX, (PZ_C1 - PZ_C0 + 1) * TILE_PX, (PZ_R1 - PZ_R0 + 1) * TILE_PX};
    n_pause_escondido = 0;
    for (int id = 0; id < MAX_SPRITES + MAX_POLYS; id++) {
        Obj *o = obj_get(id);
        if (o && o->kind == OBJ_SPRITE && o->visible &&
            rect_overlap(panel, (Rect){o->x, o->y, SPRITE_SZ, SPRITE_SZ})) {
            obj_set_visible(id, 0);
            pause_escondido[n_pause_escondido++] = id; //guarda para mostrar de novo
        }
    }

    //desenha a moldura e o fundo do painel com tiles
    for (int r = PZ_R0; r <= PZ_R1; r++)
        for (int c = PZ_C0; c <= PZ_C1; c++) {
            int t = TL_PLATE_FILL;
            if (r == PZ_R0) t = c == PZ_C0 ? TL_FRAME_TL : c == PZ_C1 ? TL_FRAME_TR : TL_FRAME_T;
            else if (r == PZ_R1) t = c == PZ_C0 ? TL_FRAME_BL : c == PZ_C1 ? TL_FRAME_BR : TL_FRAME_B;
            else if (c == PZ_C0) t = TL_FRAME_L;
            else if (c == PZ_C1) t = TL_FRAME_R;
            map_set_tile_override(r, c, t);
        }

    int px = (PZ_C0 + PZ_C1 + 1) * TILE_PX / 2 - SPRITE_SZ; //"PAUSE!" centralizado
    pause_obj[0] = obj_sprite(px, (PZ_R0 + 1) * TILE_PX, PAT_PAUSE_L, 3);
    pause_obj[1] = obj_sprite(px + SPRITE_SZ, (PZ_R0 + 1) * TILE_PX, PAT_PAUSE_R, 3);
    pause_obj[2] = obj_sprite(0, 0, PAT_SETA, 3);
    pause_arrow();
    printf("[game] PAUSE\n");
}

//fecha o pause e volta ao jogo
static void pause_close(void)
{
    for (int k = 0; k < 3; k++)
        obj_free(pause_obj[k]);
    for (int i = 0; i < n_pause_escondido; i++) //mostra de novo os sprites escondidos
        obj_set_visible(pause_escondido[i], 1);
    n_pause_escondido = 0;
    hud_redraw(); //tira o painel e recoloca o hud
    state = ST_JOGO;
}

//telas: abertura, menu e fim de jogo

//efeitos das telas (só sprites, não gastam tiles)
//abertura/menu: fogos de artifício no céu (brilho subindo + explosão em cruz)
//abertura: duas bombas "respirando" ao lado do APERTE ENTER
//finais: troféu sobre o vencedor, morte do perdedor, confete caindo
#define N_FW 2 //fogos de artifício ao mesmo tempo
#define N_CONF 12 //quantidade de confetes
typedef struct { int t, x, y, id[5]; } Firework; //tempo, posição e sprites do fogo de artifício
static Firework fw[N_FW];
static int conf_id[N_CONF], conf_x[N_CONF], conf_y[N_CONF]; //sprites e posições dos confetes
static int fx_bomb[2], fx_trophy, fx_trophy_x; //bombas da abertura e troféu
static unsigned fx_seed = 777u; //semente dos efeitos (separada da do mapa)

//número pseudoaleatório de 0 a n-1 para os efeitos
static int fx_rnd(int n)
{
    fx_seed = fx_seed * 1103515245u + 12345u;
    return (int)((fx_seed >> 16) % (unsigned)n);
}

//zera os efeitos (chamado logo depois de obj_init())
static void fx_reset(void)
{
    for (int i = 0; i < N_FW; i++) {
        fw[i].t = -1 - i * 25; //começam em momentos diferentes
        for (int k = 0; k < 5; k++) fw[i].id[k] = OBJ_NONE;
    }
    for (int i = 0; i < N_CONF; i++) conf_id[i] = OBJ_NONE;
    fx_bomb[0] = fx_bomb[1] = fx_trophy = OBJ_NONE;
}

//céu fora da placa do logotipo e longe dos painéis
static const int FW_X[] = {24, 40, 272, 288};

//avança um quadro dos fogos de artifício
static void fireworks_step(void)
{
    static const int DX[4] = {16, -16, 0, 0}, DY[4] = {0, 0, 16, -16}; //braços da cruz
    for (int i = 0; i < N_FW; i++) {
        Firework *f = &fw[i];
        f->t++;
        if (f->t == 0) { //sobe um brilho
            f->x = FW_X[fx_rnd(4)];
            f->y = 24 + fx_rnd(40);
            f->id[0] = obj_sprite(f->x, f->y + 40, PAT_FOGUETES[fx_rnd(3)], 2);
        } else if (f->t > 0 && f->t < 10) { //subindo
            obj_set_pos(f->id[0], f->x, f->y + 40 - f->t * 4);
        } else if (f->t == 10) { //estoura em cruz
            obj_set_pattern(f->id[0], EXPL_CENTER.pat);
            obj_set_pos(f->id[0], f->x, f->y);
            for (int d = 0; d < 4; d++) {
                Piece pc = EXPL_ARM[d][PART_TIP];
                f->id[d + 1] = obj_sprite(f->x + DX[d], f->y + DY[d], pc.pat, 2);
                obj_set_flip(f->id[d + 1], pc.flip_h, pc.flip_v);
            }
        } else if (f->t > 10 && f->t < 22) { //no fim pisca
            if (f->t > 17)
                for (int k = 0; k < 5; k++) obj_set_visible(f->id[k], f->t & 1);
        } else if (f->t == 22) { //apaga
            for (int k = 0; k < 5; k++) { obj_free(f->id[k]); f->id[k] = OBJ_NONE; }
            f->t = -20 - fx_rnd(30); //espera e repete
        }
    }
}

//efeitos da tela de abertura
static void title_fx_start(void)
{
    fx_reset();
    int y = TITLE_BLINK_ROW * TILE_PX - 4;
    fx_bomb[0] = obj_sprite((TITLE_BLINK_COL - 4) * TILE_PX, y, PAT_BOMBA[0], 2); //bomba à esquerda do texto
    fx_bomb[1] = obj_sprite((TITLE_BLINK_COL + TITLE_BLINK_LEN + 2) * TILE_PX, y, PAT_BOMBA[1], 2); //bomba à direita
}

//efeitos da tela final: troféu, jogador morto e confete
static void end_fx_start(int result)
{
    fx_reset();
    if (result != RES_DRAW) {
        int win_x = result == RES_BA ? PORT_BA_X : PORT_VI_X; //retrato do vencedor
        int lose_x = result == RES_BA ? PORT_VI_X : PORT_BA_X; //retrato do perdedor
        fx_trophy_x = win_x + 8;
        fx_trophy = obj_sprite(fx_trophy_x, PORT_Y - 20, PAT_TROFEU, 2);
        obj_sprite(lose_x + 8, PORT_Y + 16, PAT_MORTE[result == RES_BA ? 1 : 0], 1);
    }
    for (int i = 0; i < N_CONF; i++) {
        conf_x[i] = (i & 1) ? 236 + fx_rnd(68) : fx_rnd(76); //fora do painel
        conf_y[i] = fx_rnd(SCREEN_H + 16) - 16;
        conf_id[i] = obj_sprite(conf_x[i], conf_y[i] < 0 ? 0 : conf_y[i], PAT_FOGUETES[i % 3], 3);
        obj_set_visible(conf_id[i], conf_y[i] >= 0);
    }
}

//avança as animações da tela atual
static void screen_fx_step(void)
{
    fx_tick++;
    switch (state) {
    case ST_ABERTURA: //fogos e bombas respirando
        fireworks_step();
        for (int p = 0; p < 2; p++)
            obj_set_pattern(fx_bomb[p], (fx_tick / 10 + p) & 1 ? PAT_BOMBA_PULSO[p] : PAT_BOMBA[p]);
        break;
    case ST_MENU: //só fogos
        fireworks_step();
        break;
    case ST_FIM_BA: case ST_FIM_VI: case ST_FIM_EMPATE: //troféu pulando e confete caindo
        if (fx_trophy != OBJ_NONE)
            obj_set_pos(fx_trophy, fx_trophy_x, PORT_Y - 20 - ((fx_tick / 6) & 1) * 2);
        for (int i = 0; i < N_CONF; i++) {
            conf_y[i] += 2;
            if (conf_y[i] > SCREEN_H) { conf_y[i] = -16; conf_x[i] = (i & 1) ? 236 + fx_rnd(68) : fx_rnd(76); } //volta para o topo
            int sway = ((conf_y[i] / 16 + i) & 1) ? 1 : -1; //balanço lateral
            conf_x[i] += sway;
            //fora da tela (x ou y < 0) fica escondido: sprite só aceita 0..511
            obj_set_visible(conf_id[i], conf_y[i] >= 0 && conf_x[i] >= 0);
            obj_set_pos(conf_id[i], conf_x[i] < 0 ? 0 : conf_x[i], conf_y[i] < 0 ? 0 : conf_y[i]);
        }
        break;
    default:
        break;
    }
}

//posiciona a seta do menu e destaca a opção escolhida
static void menu_arrow_pos(void)
{
    int row = menu_sel == MENU_PLAY ? MENU_CURSOR0_ROW : MENU_CURSOR1_ROW;
    int bob = ((fx_tick / 8) & 1) * 2; //balanço de 2 pixels
    obj_set_pos(menu_arrow, MENU_CURSOR0_COL * TILE_PX - 4 + bob, row * TILE_PX - 4);
    screen_text(MENU_CURSOR0_ROW, MENU_OPT_COL, "JOGAR", menu_sel == MENU_PLAY);
    screen_text(MENU_CURSOR1_ROW, MENU_OPT_COL, "SAIR", menu_sel == MENU_EXIT);
}

//vai para a tela de abertura
static void goto_title(void)
{
    state = ST_ABERTURA;
    obj_init();
    screen_open(SCR_TITLE, wins[0], wins[1]);
    title_fx_start();
}

//vai para o menu inicial
static void goto_menu(void)
{
    state = ST_MENU;
    menu_sel = MENU_PLAY;
    obj_init();
    fx_reset();
    screen_open(SCR_MENU, wins[0], wins[1]);
    menu_arrow = obj_sprite(0, 0, PAT_SETA, 3);
    menu_arrow_pos();
}

//vai para a tela final do resultado
static void goto_end(int result)
{
    state = result == RES_BA ? ST_FIM_BA : result == RES_VI ? ST_FIM_VI : ST_FIM_EMPATE;
    obj_init();
    screen_open(result == RES_BA ? SCR_END_BA : result == RES_VI ? SCR_END_VI : SCR_END_DRAW,
                wins[0], wins[1]);
    end_fx_start(result);
}

//começa a partida a partir do menu
static void start_match(void)
{
    map_invalidate(); //a tela do menu sobrescreveu os tiles
    game_init();
    if (screens_on)
        intro_timer = INTRO_LEN; //animação de bombas antes de valer
}

//menus: qualquer jogador navega com cima/baixo e confirma com b ou enter
static void ui_update(const Input *in)
{
    int confirm = in->bomb1 || in->bomb2; //b ou enter
    int dy = in->dy1 ? in->dy1 : in->dy2; //cima/baixo de qualquer jogador

    screen_tick();
    screen_fx_step();
    switch (state) {
    case ST_ABERTURA:
        if (confirm) goto_menu();
        break;
    case ST_MENU:
        if (dy < 0) menu_sel = MENU_PLAY;
        if (dy > 0) menu_sel = MENU_EXIT;
        menu_arrow_pos();
        if (confirm) {
            if (menu_sel == MENU_PLAY) start_match();
            else { quit_flag = 1; printf("[game] SAIR\n"); }
        }
        break;
    case ST_FIM_BA: case ST_FIM_VI: case ST_FIM_EMPATE:
        if (confirm) goto_menu(); //espera o clique para reiniciar
        break;
    default:
        break;
    }
}

//teclas durante o pause: escolhe entre continuar e sair
static void pause_update(const Input *in)
{
    fx_tick++;
    int dy = in->dy1 ? in->dy1 : in->dy2;
    if (dy < 0) pause_sel = 0;
    if (dy > 0) pause_sel = 1;
    pause_arrow();

    if (in->pause || ((in->bomb1 || in->bomb2) && pause_sel == 0)) {
        pause_close(); //CONTINUAR
    } else if ((in->bomb1 || in->bomb2) && pause_sel == 1) {
        wins[0] = wins[1] = 0; //SAIR: volta ao menu zerando tudo
        n_pause_escondido = 0;
        goto_menu();
    }
}

//liga as telas e começa pela abertura
void game_start_menu(void)
{
    screens_on = 1;
    goto_title();
}

//interface do jogo

//"UPS nn FPS nn" no canto inferior esquerdo (valores medidos pelo perf.c)
static void perf_overlay(void)
{
    char txt[32];
    int u = perf_ups(), f = perf_fps();
    u = u < 0 ? 0 : u > 99 ? 99 : u; //limita a 2 dígitos
    f = f < 0 ? 0 : f > 99 ? 99 : f;
    snprintf(txt, sizeof txt, "UPS %2d FPS %2d", u, f);
    if (state == ST_JOGO || state == ST_PAUSE)
        map_text(PERF_ROW, 0, txt);
    else
        screen_text(PERF_ROW, 0, txt, 0);
}

static void game_step(void);

//um quadro de lógica (chamado pela thread do jogo)
void game_update(void)
{
    game_step();
    perf_overlay();
}

//lógica de um quadro: entrada, movimento, bombas, fogo, itens e tempo
static void game_step(void)
{
    Input in;
    input_poll(&in);

    if (state == ST_PAUSE) { pause_update(&in); return; }
    if (state != ST_JOGO) { ui_update(&in); return; }

    if (intro_timer > 0) { intro_step(); return; } //animação: ninguém anda

    if (in.pause && !round_over) { pause_open(); return; }

    {
        const int dx[2] = {in.dx1, in.dx2}, dy[2] = {in.dy1, in.dy2}; //direções de cada jogador
        const int bm[2] = {in.bomb1, in.bomb2}; //colocar bomba
        const int kk[2] = {in.kick1, in.kick2}; //chutar

        for (int p = 0; p < NPLAYERS; p++) {
            if (!pl[p].vivo)
                continue;
            int ix = round_over ? 0 : dx[p], iy = round_over ? 0 : dy[p]; //rodada acabou: ninguém anda
            const Obj *o = obj_get(pl[p].obj);
            int x0 = o->x, y0 = o->y; //posição antes de andar

            obj_move(pl[p].obj, ix * STEP, iy * STEP);
            animate(p, ix, iy, o->x != x0 || o->y != y0);
            if (!round_over && bm[p])
                coloca_bomba(p);
            if (!round_over && kk[p])
                chutar(p);
        }
    }

    update_bombs();
    if (!round_over) {
        check_fogo_hits();
        pick_items();

        //cronômetro: para em 00:00; encolhe a cada 30 s
        if (time_left > 0) {
            time_left--;
            if (time_left > 0 && time_left % ENCOLHER_FRAMES == 0 && encolher_level < MAX_ENCOLHER)
                encolher(++encolher_level);
            hud_time();
        }
        apply_hits();
        if (!round_over && time_left == 0) { //tempo acabou
            time_up = 1;
            round_over = 1;
            over_timer = RESTART_DELAY;
            printf("[game] TEMPO ESGOTADO\n");
        }
    }
    update_fogo();

    if (round_over && --over_timer <= 0) //fim do atraso da rodada
        end_of_round();
}

//envia ao hardware o que mudou (chamado pela thread gráfica)
void game_draw(void)
{
    switch (state) {
    case ST_JOGO:
    case ST_PAUSE:
        map_draw(); //cenário + hud + painel do pause (só o que mudou)
        break;
    default:
        screen_draw(); //abertura / menu / fim
        break;
    }
    obj_draw(); //sprites (jogadores, bombas, fogo, vidas, seta...)
}

int game_quit(void) { return quit_flag; } //1 = escolheu sair no menu
GState game_state(void) { return state; } //estado atual
int game_lives(int p) { return (p >= 0 && p < NPLAYERS) ? pl[p].vidas : 0; } //vidas do jogador p
int game_time_left(void) { return (time_left + GAME_FPS - 1) / GAME_FPS; } //segundos restantes
int game_intro_running(void) { return intro_timer > 0; } //1 = animação de abertura rodando
void game_set_seed(unsigned s) { seed = s; } //semente do sorteio do mapa

//testes: quantos blocos escondem cada item na rodada atual
int dbg_item_counts(int *fogo_n, int *life_n, int *chute_n, int *blocks)
{
    *fogo_n = *life_n = *chute_n = *blocks = 0;
    for (int r = 0; r < MAP_ROWS; r++)
        for (int c = 0; c < MAP_COLS; c++)
            if (map_get(r, c) == MT_BLOCO) {
                (*blocks)++;
                if (escondido[r][c] == ITEM_FOGO) (*fogo_n)++;
                if (escondido[r][c] == ITEM_VIDA) (*life_n)++;
                if (escondido[r][c] == ITEM_CHUTE) (*chute_n)++;
            }
    return 0;
}
