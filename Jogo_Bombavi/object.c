//mesclagem de objetos, sprites, polígonos, hitbox e movimento
//só mudam a tabela de objetos (thread do jogo), protegidas pelo mutex do main.c
#include "object.h"
#include "coproc_driver.h"
#include "map.h"

#include <stdlib.h>
#include <string.h>

#define MAX_OBJS (MAX_SPRITES + MAX_POLYS) //total de objetos possíveis

//o que mudou no objeto: posição, padrão, tudo (mostrar/esconder) e espelhamento/prioridade
enum { D_POS = 1, D_PAT = 2, D_FULL = 4, D_FLIP = 8 };

static Obj objs[MAX_OBJS]; //tabela de objetos
static uint8_t spr_used[MAX_SPRITES]; //slots de sprite ocupados
static uint8_t ply_used[MAX_POLYS]; //slots de polígono ocupados
//slots a apagar no próximo obj_draw(): assim só a thread gráfica fala com o hardware
static uint8_t spr_hide[MAX_SPRITES];
static uint8_t ply_hide[MAX_POLYS];

//1 se o id existe e está em uso
static int valid(int id)
{
    return id >= 0 && id < MAX_OBJS && objs[id].kind != OBJ_FREE;
}

void obj_init(void)
{
    memset(objs, 0, sizeof objs);
    memset(spr_used, 0, sizeof spr_used);
    memset(ply_used, 0, sizeof ply_used);
    memset(spr_hide, 1, sizeof spr_hide); //apaga todos os sprites no próximo desenho
    memset(ply_hide, 1, sizeof ply_hide); //apaga todos os polígonos no próximo desenho
}

//reserva um slot de hardware e uma posição na tabela, devolve o id
static int alloc(ObjKind kind)
{
    uint8_t *used = (kind == OBJ_SPRITE) ? spr_used : ply_used;
    int n = (kind == OBJ_SPRITE) ? MAX_SPRITES : MAX_POLYS;
    int slot = -1, id = -1;

    for (int i = 0; i < n; i++) //primeiro slot livre
        if (!used[i]) { slot = i; break; }
    for (int i = 0; i < MAX_OBJS; i++) //primeira posição livre
        if (objs[i].kind == OBJ_FREE) { id = i; break; }
    if (slot < 0 || id < 0) //acabou o espaço
        return OBJ_NONE;

    used[slot] = 1;
    memset(&objs[id], 0, sizeof objs[id]);
    objs[id].kind = kind;
    objs[id].slot = slot;
    objs[id].visible = 1;
    objs[id].dirty = D_FULL; //envia tudo no próximo desenho
    return id;
}

int obj_sprite(int x, int y, int pattern, int priority)
{
    int id = alloc(OBJ_SPRITE);
    if (id < 0) return OBJ_NONE;
    Obj *o = &objs[id];
    o->x = x; o->y = y; o->pattern = pattern; o->priority = priority;
    o->hx = 0; o->hy = 0; o->hw = 16; o->hh = 16; //caixa = sprite inteiro
    return id;
}

int obj_poly(int tipo, int x, int y, int size, uint8_t cor)
{
    int id = alloc(OBJ_POLY);
    if (id < 0) return OBJ_NONE;
    Obj *o = &objs[id];
    o->x = x; o->y = y; o->tipo = tipo; o->size = size; o->cor = cor;
    o->hx = 0; o->hy = 0; o->hw = size; o->hh = size; //caixa = size x size
    return id;
}

void obj_free(int id)
{
    if (!valid(id)) return;
    Obj *o = &objs[id];
    if (o->kind == OBJ_SPRITE) { spr_hide[o->slot] = 1; spr_used[o->slot] = 0; } //apaga e libera o slot
    else { ply_hide[o->slot] = 1; ply_used[o->slot] = 0; }
    memset(o, 0, sizeof *o);
}

Obj *obj_get(int id)
{
    return valid(id) ? &objs[id] : NULL;
}

void obj_set_hitbox(int id, int hx, int hy, int hw, int hh)
{
    if (!valid(id)) return;
    objs[id].hx = hx; objs[id].hy = hy; objs[id].hw = hw; objs[id].hh = hh;
}

void obj_set_layer(int id, uint32_t layer, uint32_t mask)
{
    if (!valid(id)) return;
    objs[id].layer = layer; objs[id].mask = mask;
}

void obj_set_solid(int id, uint32_t solid)
{
    if (valid(id)) objs[id].solid = solid;
}

void obj_set_pos(int id, int x, int y)
{
    if (!valid(id)) return;
    objs[id].x = x; objs[id].y = y; objs[id].dirty |= D_POS;
}

void obj_set_pattern(int id, int pattern)
{
    if (!valid(id) || objs[id].pattern == pattern) return; //sem mudança = sem envio
    objs[id].pattern = pattern; objs[id].dirty |= D_PAT;
}

void obj_set_flip(int id, int flip_h, int flip_v)
{
    if (!valid(id)) return;
    flip_h = flip_h != 0; flip_v = flip_v != 0; //normaliza para 0 ou 1
    if (objs[id].flip_h == flip_h && objs[id].flip_v == flip_v) return; //sem mudança
    objs[id].flip_h = flip_h; objs[id].flip_v = flip_v; objs[id].dirty |= D_FLIP;
}

void obj_set_color(int id, uint8_t cor)
{
    if (!valid(id)) return;
    objs[id].cor = cor; objs[id].dirty |= D_FULL;
}

void obj_set_priority(int id, int priority)
{
    Obj *o = obj_get(id);
    if (!o || o->priority == priority) return;
    o->priority = priority;
    o->dirty |= D_FLIP; //prioridade vai junto da config (SET_CFG)
}

void obj_set_visible(int id, int visible)
{
    if (!valid(id)) return;
    objs[id].visible = visible != 0; objs[id].dirty |= D_FULL;
}

//colisão

Rect obj_hitbox(int id)
{
    if (!valid(id)) return (Rect){0, 0, 0, 0};
    const Obj *o = &objs[id];
    return (Rect){o->x + o->hx, o->y + o->hy, o->hw, o->hh}; //hitbox em coordenadas de tela
}

int obj_overlap(int a, int b)
{
    return valid(a) && valid(b) && rect_overlap(obj_hitbox(a), obj_hitbox(b));
}

int obj_touching(int id, uint32_t mask, int *out, int max)
{
    int n = 0; //quantos encontrados
    if (!valid(id)) return 0;
    for (int i = 0; i < MAX_OBJS && n < max; i++)
        if (i != id && objs[i].kind != OBJ_FREE && (objs[i].layer & mask) && obj_overlap(id, i))
            out[n++] = i;
    return n;
}

//o objeto, se estivesse em (x, y), bateria no mapa ou em objeto sólido?
static int blocked_at(int id, int x, int y)
{
    const Obj *o = &objs[id];
    Rect r = {x + o->hx, y + o->hy, o->hw, o->hh}; //hitbox na posição testada

    if (map_rect_blocked(r, o->layer))
        return 1;
    for (int i = 0; i < MAX_OBJS; i++)
        if (i != id && objs[i].kind != OBJ_FREE && (objs[i].solid & o->layer) &&
            rect_overlap(r, obj_hitbox(i)))
            return 1;
    return 0;
}

//arredonda o pixel para o início da célula mais próxima
static int nearest_cell(int v)
{
    return ((v + CELL_PX / 2) / CELL_PX) * CELL_PX;
}

//1 pixel, se bateu mas está a poucos px do alinhamento da "faixa" da
//grade e a faixa está livre, escorrega 1 px em direção a ela (ajuda de
//quina: facilita virar em corredores do tamanho do personagem)
static int step(int id, int sx, int sy)
{
    Obj *o = &objs[id];

    if (!blocked_at(id, o->x + sx, o->y + sy)) { //caminho livre: anda
        o->x += sx; o->y += sy;
        return 1;
    }
    if (o->snap <= 0) //sem ajuda de quina
        return 0;

    if (sx) { //andando na horizontal: corrige y
        int t = nearest_cell(o->y), d = t - o->y;
        if (d && abs(d) <= o->snap && !blocked_at(id, o->x + sx, t)) {
            o->y += d > 0 ? 1 : -1;
            return 1;
        }
    } else { //andando na vertical: corrige x
        int t = nearest_cell(o->x), d = t - o->x;
        if (d && abs(d) <= o->snap && !blocked_at(id, t, o->y + sy)) {
            o->x += d > 0 ? 1 : -1;
            return 1;
        }
    }
    return 0;
}

int obj_move(int id, int dx, int dy)
{
    int res = 0;
    if (!valid(id)) return 0;

    int sx = dx > 0 ? 1 : -1; //sentido em x
    for (int n = abs(dx); n > 0; n--)
        if (!step(id, sx, 0)) { res |= OBJ_BLOCKED_X; break; }

    int sy = dy > 0 ? 1 : -1; //sentido em y
    for (int n = abs(dy); n > 0; n--)
        if (!step(id, 0, sy)) { res |= OBJ_BLOCKED_Y; break; }

    if (dx || dy)
        objs[id].dirty |= D_POS;
    return res;
}

//desenho
void obj_draw(void) //só obj_draw() envia comandos ao hardware (thread gráfica), as outras funções
{
    //apaga os slots liberados (se não foram reaproveitados neste quadro)
    for (int i = 0; i < MAX_SPRITES; i++)
        if (spr_hide[i]) { if (!spr_used[i]) coproc_spr_esconde(i); spr_hide[i] = 0; }
    for (int i = 0; i < MAX_POLYS; i++)
        if (ply_hide[i]) { if (!ply_used[i]) coproc_poly_esconde(i); ply_hide[i] = 0; }

    for (int i = 0; i < MAX_OBJS; i++) {
        Obj *o = &objs[i];
        if (o->kind == OBJ_FREE || !o->dirty) //nada para enviar
            continue;

        if (o->kind == OBJ_SPRITE) {
            if (o->dirty & D_FULL) { //envia tudo de novo
                if (o->visible) {
                    coproc_spr_mostra(o->slot, o->x, o->y, o->pattern, o->priority);
                    if (o->flip_h || o->flip_v) //show zera o flip: reaplica
                        coproc_spr_cfg(o->slot, o->flip_h, o->flip_v, o->priority);
                } else {
                    coproc_spr_esconde(o->slot);
                }
            } else { //envia só o que mudou
                if (o->dirty & D_PAT) coproc_spr_padrao(o->slot, o->pattern);
                if (o->dirty & D_FLIP) coproc_spr_cfg(o->slot, o->flip_h, o->flip_v, o->priority);
                if (o->dirty & D_POS) coproc_spr_pos(o->slot, o->x, o->y);
            }
        } else { //polígono: redesenha inteiro
            if (o->visible) coproc_poly_desenha(o->slot, o->tipo, o->x, o->y, o->size, o->cor);
            else coproc_poly_esconde(o->slot);
        }
        o->dirty = 0; //tudo enviado
    }
}