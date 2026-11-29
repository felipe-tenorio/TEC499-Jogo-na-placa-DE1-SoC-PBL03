@coproc_driver.s: driver do coprocessador gráfico (hps armv7 / linux)
@camada de acesso ao hardware, chamada pelo código c (aapcs)
@é a única camada que conhece a isa: recebe parâmetros (sprite, tile,
@polígono...), confere as faixas, monta a palavra da instrução e envia
@documentação: coproc_driver.h e API_Driver_Coprocessador.pdf
@
@inicialização e controle
@int coproc_init(void); abre, confere o .sof, reset total
@void coproc_close(void);
@int coproc_status(void); pio_status (0..255) ou -4
@int coproc_espera(void); espera fifo vazia e busy = 0
@int coproc_reset(int total); 0 = isa, ≠0 = isa + gráficos + estado padrão
@int coproc_ctrl(int cmd); comando CTRL 1..7
@int coproc_modo_fila(int on); 1 = só acumula, 0 = executa
@int coproc_passo(void); executa 1 instrução da fila
@int coproc_fila_qtd(void); nº de instruções na fifo (0..32)
@recursos
@int coproc_bg_carrega(int alvo, const uint8_t *mapa); tilemap 40x30
@background
@int coproc_bg_tile(int alvo, int linha, int coluna, int tile);
@int coproc_bg_scroll(int x, int y);
@int coproc_bg_move(int dx, int dy);
@int coproc_bg_troca(void);
@sprites
@int coproc_spr_mostra(int idx, int x, int y, int padrao, int prioridade);
@int coproc_spr_pos(int idx, int x, int y);
@int coproc_spr_move(int idx, int dx, int dy);
@int coproc_spr_padrao(int idx, int padrao);
@int coproc_spr_cfg(int idx, int flip_h, int flip_v, int prioridade);
@int coproc_spr_esconde(int idx);
@polígonos
@int coproc_poly_desenha(int slot, int tipo, int x, int y, int tamanho, int cor);
@int coproc_poly_move(int slot, int dx, int dy);
@int coproc_poly_cor(int slot, int cor);
@int coproc_poly_tamanho(int slot, int tamanho);
@int coproc_poly_esconde(int slot);
@camadas e prioridade
@int coproc_camadas(int bg, int spr, int poly);
@int coproc_prioridade(int sprite_sobre_poly);
@controle de quadro
@int coproc_quadro_fim(void); SWAP_FB
@int coproc_espera_vsync(void); WAIT_VS
@
@retornos: 0 ok, -1 fifo cheia, -2 timeout, -3 halt, -4 não iniciado,
@-5 hardware sem suporte a CTRL, -6 parâmetro inválido (nada é enviado)
@-1/-2/-3 ficam guardados em erro_hw até coproc_reset/coproc_init
@
@caminho: hps --(ponte lw, 0xFF200000)--> pios --> pio_cmd_iface --> fifo
@pio_cmd_data lw + 0x10010 (32 bits, saída) palavra da instrução
@pio_cmd_push lw + 0x10020 (1 bit, saída) borda de subida = push (valid)
@pio_status lw + 0x10030 (8 bits, entrada)
@[0]busy [1]modo_fila [2]fifo_full [3]fifo_empty [4]vsync [5]halt
@[6]tilemap na tela (0=a,1=b) [7]frame buffer na tela (0=a,1=b)
@done: não há bit próprio; "terminou" = fifo vazia e busy = 0
@
@montar junto com o c: gcc -O2 -Wall -o prog prog.c coproc_driver.s
@
@aapcs: argumentos em r0-r3 (5º e 6º na pilha), retorno em r0;
@r4-r11 preservados; r7 guarda o número da syscall
@registradores do coprocessador: r1 e r2 são usados como temporários
@pelas funções *_move (MOVI + MOV_*), os outros não são tocados

    .syntax unified
    .arch armv7-a
    .arm

@endereços (soc_system.qsys / hps_0.h)
    .equ LW_PAGINA, 0xFF200 @0xFF200000 / 4096 (mmap2 usa páginas)
    .equ LW_SPAN, 0x20000 @mapeia 128 kb da ponte lw
    .equ PIO_OFS, 0x10000 @os 3 pios ficam em lw + 0x100x0
    .equ OFS_DATA, 0x10 @pio_cmd_data - PIO_OFS
    .equ OFS_PUSH, 0x20 @pio_cmd_push - PIO_OFS
    .equ OFS_STATUS, 0x30 @pio_status - PIO_OFS

@bits de status
    .equ ST_BUSY, 0x01 @executando
    .equ ST_FILA, 0x02 @modo fila ligado
    .equ ST_FULL, 0x04 @fifo cheia
    .equ ST_EMPTY, 0x08 @fifo vazia
    .equ ST_HALT, 0x20 @parado

@opcodes da isa (control_unit.v)
    .equ OP_WAIT_VS, 1
    .equ OP_SWAP_FB, 2
    .equ OP_SET_LAYER, 3
    .equ OP_SET_BG_X, 4
    .equ OP_SET_BG_Y, 5
    .equ OP_MOV_BG, 6
    .equ OP_SPR_POS, 7
    .equ OP_SPR_MOV, 8
    .equ OP_SPR_CFG, 9
    .equ OP_SPR_HIDE, 10
    .equ OP_SPR_PAT, 12
    .equ OP_PLY_DRAW, 13
    .equ OP_PLY_ADJ, 14
    .equ OP_PLY_COR, 15
    .equ OP_PLY_MOV, 16
    .equ OP_PLY_HIDE, 17
    .equ OP_SET_PRI, 18
    .equ OP_MOVI, 21
    .equ OP_SWAP_BG, 27
    .equ OP_SET_TILE, 28
    .equ OP_CTRL, 62

@comandos CTRL (opcode 62, não entram na fifo)
    .equ C_FILA_ON, 1
    .equ C_FILA_OFF, 2
    .equ C_PASSO, 3
    .equ C_RESET_ISA, 4
    .equ C_RESET_TOTAL, 5
    .equ C_VER_QTD, 6 @pio_status = {1, modo_fila, qtd[5:0]}
    .equ C_VER_STATUS, 7

@palavras fixas
    .equ W_MOVI_R1, (1 << 6) | OP_MOVI @MOVI r1, imm (imm em [29:14])
    .equ W_MOVI_R2, (2 << 6) | OP_MOVI @MOVI r2, imm
    .equ W_RS1_RT2, (2 << 14) | (1 << 10) @campos rs = r1, rt = r2

@syscalls linux arm eabi (número em r7)
    .equ SYS_OPEN, 5
    .equ SYS_CLOSE, 6
    .equ SYS_MUNMAP, 91
    .equ SYS_NANOSLEEP, 162
    .equ SYS_MMAP2, 192

    .equ O_RDWR_SYNC, 0x101002 @O_RDWR | O_SYNC (acesso não cacheado)
    .equ PROT_RW, 3 @PROT_READ | PROT_WRITE
    .equ MAP_SHARED, 1

    .equ TIMEOUT_POLLS, 20000 @20000 x 100 us = 2 s

@conferência de parâmetros (antes de qualquer push: sai por ret_invalido)
@CHECA reg, lim: exige 0 <= reg < lim (comparação sem sinal pega negativos)
    .macro CHECA reg, lim
    cmp \reg, #\lim
    bhs ret_invalido
    .endm
@CHECA_DELTA reg: exige -256 <= reg <= 255 (9 bits com sinal), usa ip
    .macro CHECA_DELTA reg
    add ip, \reg, #256
    cmp ip, #512
    bhs ret_invalido
    .endm
@BOOL reg: reg = (reg != 0)
    .macro BOOL reg
    cmp \reg, #0
    movne \reg, #1
    .endm

@dados
    .data
    .align 2
fd_mem: .word -1 @descritor de /dev/mem
lw_base: .word 0 @endereço virtual da ponte lw
pio_base: .word 0 @lw_base + 0x10000 (0 = não iniciado)
erro_hw: .word 0 @último erro de sincronismo (-1/-2/-3) ou 0

    .section .rodata
    .align 2
caminho: .asciz "/dev/mem"
    .align 2
espera_ts: .word 0, 100000 @struct timespec {0 s, 100 000 ns}

    .text

@inicialização e controle

@int coproc_init(void)
@abre /dev/mem, mapeia a ponte lw, confere se o .sof tem o comando CTRL
@e faz o reset total (estado padrão), retorna 0, -errno, -5 ou erro do reset
    .global coproc_init
    .type coproc_init, %function
coproc_init:
    push {r4, r5, r6, r7, r8, lr}

    ldr r0, =pio_base @já iniciado? retorna 0
    ldr r0, [r0]
    cmp r0, #0
    movne r0, #0
    bne .Linit_fim

    @fd = open("/dev/mem", O_RDWR | O_SYNC)
    ldr r0, =caminho
    ldr r1, =O_RDWR_SYNC
    mov r2, #0
    mov r7, #SYS_OPEN
    svc #0
    cmp r0, #0
    blt .Linit_fim @r0 = -errno (ex.: -13 sem sudo)
    mov r4, r0 @r4 = fd
    ldr r1, =fd_mem
    str r0, [r1]

    @base = mmap2(NULL, LW_SPAN, PROT_RW, MAP_SHARED, fd, LW_PAGINA)
    mov r0, #0
    mov r1, #LW_SPAN
    mov r2, #PROT_RW
    mov r3, #MAP_SHARED
    ldr r5, =LW_PAGINA @6º argumento (r4 = fd já está certo)
    mov r7, #SYS_MMAP2
    svc #0
    cmn r0, #4096 @-4095..-1 = erro
    bhi .Linit_erro_mmap

    ldr r1, =lw_base
    str r0, [r1] @guarda o endereço da ponte
    add r5, r0, #PIO_OFS
    ldr r1, =pio_base
    str r5, [r1] @guarda o endereço dos pios
    ldr r1, =erro_hw
    mov r0, #0
    str r0, [r1] @sem erro guardado

    mov r1, #0 @push em nível baixo antes do 1º envio
    str r1, [r5, #OFS_PUSH]
    dsb

    @garante pio_status na página normal (um programa anterior pode
    @ter parado no meio de coproc_fila_qtd)
    ldr r4, =(C_VER_STATUS << 6) | OP_CTRL
    bl envia_palavra

    @o .sof precisa ter o CTRL: liga e desliga o modo fila e confere
    mov r0, #1
    bl coproc_modo_fila
    bl coproc_status
    and r6, r0, #ST_FILA @deve ter ligado
    mov r0, #0
    bl coproc_modo_fila
    bl coproc_status
    and r8, r0, #ST_FILA @deve ter desligado
    cmp r6, #0
    beq .Linit_sem_ctrl
    cmp r8, #0
    bne .Linit_sem_ctrl
    bl coproc_fila_qtd @bit 7 da página VER_QTD deve vir em 1
    cmp r0, #0
    blt .Linit_sem_ctrl

    mov r0, #1
    bl coproc_reset @reset total + estado padrão
    b .Linit_fim

.Linit_sem_ctrl:
    bl coproc_close
    mvn r0, #4 @-5
    b .Linit_fim

.Linit_erro_mmap:
    mov r5, r0 @guarda -errno
    mov r0, r4
    mov r7, #SYS_CLOSE @fecha o /dev/mem
    svc #0
    ldr r1, =fd_mem
    mvn r0, #0
    str r0, [r1] @fd_mem = -1
    mov r0, r5
.Linit_fim:
    pop {r4, r5, r6, r7, r8, pc}
    .size coproc_init, . - coproc_init

@void coproc_close(void)
@desfaz o mapeamento e fecha o /dev/mem
    .global coproc_close
    .type coproc_close, %function
coproc_close:
    push {r4, r5, r7, lr}

    ldr r4, =lw_base
    ldr r0, [r4]
    cmp r0, #0
    beq 1f @nada mapeado
    mov r1, #LW_SPAN
    mov r7, #SYS_MUNMAP @munmap(lw_base, LW_SPAN)
    svc #0
    mov r0, #0
    str r0, [r4] @lw_base = 0
    ldr r1, =pio_base
    str r0, [r1] @pio_base = 0
1:
    ldr r4, =fd_mem
    ldr r0, [r4]
    cmp r0, #0
    blt 2f @arquivo já fechado
    mov r7, #SYS_CLOSE @close(fd_mem)
    svc #0
    mvn r0, #0
    str r0, [r4] @fd_mem = -1
2:
    pop {r4, r5, r7, pc}
    .size coproc_close, . - coproc_close

@int coproc_status(void)
@lê pio_status (8 bits), retorna -4 se o driver não foi iniciado
    .global coproc_status
    .type coproc_status, %function
coproc_status:
    ldr r1, =pio_base
    ldr r1, [r1]
    cmp r1, #0
    mvneq r0, #3 @-4 = COPROC_ERR_NAO_INIT
    bxeq lr
    ldr r0, [r1, #OFS_STATUS]
    and r0, r0, #0xFF @só os 8 bits do status
    bx lr
    .size coproc_status, . - coproc_status

@int coproc_espera(void)
@espera o coprocessador terminar tudo: fifo vazia e busy = 0
@retorno: 0 | -2 não terminou em 2 s (modo fila ligado?) | -3 halt | -4
    .global coproc_espera
    .type coproc_espera, %function
coproc_espera:
    push {r4, r5, r6, lr}
    bl pega_base
    beq 1f
    bl espera_fim
1:
    pop {r4, r5, r6, pc}
    .size coproc_espera, . - coproc_espera

@int coproc_ctrl(int cmd)
@envia o comando CTRL 'cmd' (1..7), não entra na fifo: vale na hora,
@mesmo com a fifo cheia ou em halt; RESET_ISA/RESET_TOTAL limpam o erro
@guardado, retorno: 0 | -4 | -6 (cmd fora de 1..7)
    .global coproc_ctrl
    .type coproc_ctrl, %function
coproc_ctrl:
    sub ip, r0, #1
    CHECA ip, 7 @1..7
    push {r4, r5, r6, lr}
    mov r6, r0 @r6 = cmd
    mov r4, #OP_CTRL
    orr r4, r4, r0, lsl #6 @palavra = (cmd << 6) | 62
    bl pega_base
    beq .Lctrl_fim
    bl envia_palavra
    cmp r6, #C_RESET_ISA @reset: o erro guardado deixa de valer
    cmpne r6, #C_RESET_TOTAL
    ldreq r1, =erro_hw
    moveq r0, #0
    streq r0, [r1]
    mov r0, #0
.Lctrl_fim:
    pop {r4, r5, r6, pc}
    .size coproc_ctrl, . - coproc_ctrl

@int coproc_modo_fila(int on) on != 0: fifo só acumula; 0: executa
    .global coproc_modo_fila
    .type coproc_modo_fila, %function
coproc_modo_fila:
    cmp r0, #0
    movne r0, #C_FILA_ON
    moveq r0, #C_FILA_OFF
    b coproc_ctrl @chamada de cauda (retorna dela)
    .size coproc_modo_fila, . - coproc_modo_fila

@int coproc_reset(int total)
@total = 0: RESET_ISA (limpa fifo, fsm, halt e r1..r15)
@total ≠ 0: RESET_TOTAL (+ sprites e polígonos escondidos, scroll 0,
@sprite sobre polígono, modo fila desligado) e liga as 3 camadas,
@mostrando o quadro limpo (SWAP_FB); limpa o erro guardado
@retorno: 0 | -4 | erro do envio
    .global coproc_reset
    .type coproc_reset, %function
coproc_reset:
    push {r4, lr}
    movs r4, r0 @r4 = total (z = 1 se 0)
    movne r0, #C_RESET_TOTAL
    moveq r0, #C_RESET_ISA
    bl coproc_ctrl
    cmp r0, #0
    bne 1f @não iniciado
    cmp r4, #0
    beq 1f @só isa: pronto
    mov r0, #1
    mov r1, #1
    mov r2, #1
    bl coproc_camadas @fundo, sprites e polígonos ligados
    cmp r0, #0
    bne 1f
    bl coproc_quadro_fim @mostra o quadro já limpo
1:
    pop {r4, pc}
    .size coproc_reset, . - coproc_reset

@int coproc_passo(void)
@no modo fila, executa uma instrução e espera ela terminar (busy = 0)
@retorno: 0 | -2 timeout | -3 halt (inclusive se a instrução era halt) | -4
    .global coproc_passo
    .type coproc_passo, %function
coproc_passo:
    push {r4, r5, r6, lr}
    mov r4, #((C_PASSO << 6) | OP_CTRL)
    bl pega_base
    beq .Lpasso_fim
    bl envia_palavra @a instrução já começou ao voltar

    ldr r6, =TIMEOUT_POLLS @r6 = tentativas restantes
.Lpasso_loop:
    ldr r0, [r5, #OFS_STATUS]
    tst r0, #ST_HALT
    mvnne r0, #2 @-3
    bne .Lpasso_fim
    tst r0, #ST_BUSY
    moveq r0, #0 @terminou
    beq .Lpasso_fim
    bl espera_100us
    subs r6, r6, #1
    bne .Lpasso_loop
    mvn r0, #1 @-2
.Lpasso_fim:
    pop {r4, r5, r6, pc}
    .size coproc_passo, . - coproc_passo

@int coproc_fila_qtd(void)
@quantas instruções estão na fifo (0..32), troca o pio_status para a
@página {1, modo_fila, qtd[5:0]}, lê e volta para a página normal
@retorno: 0..32 | -4 | -5 (bit 7 não veio em 1: .sof sem comando CTRL)
    .global coproc_fila_qtd
    .type coproc_fila_qtd, %function
coproc_fila_qtd:
    push {r4, r5, r6, lr}
    bl pega_base
    beq .Lqtd_fim
    ldr r4, =(C_VER_QTD << 6) | OP_CTRL
    bl envia_palavra
    ldr r6, [r5, #OFS_STATUS] @{1, modo_fila, qtd}
    ldr r4, =(C_VER_STATUS << 6) | OP_CTRL
    bl envia_palavra @volta para a página normal
    tst r6, #0x80
    mvneq r0, #4 @-5: hardware antigo
    andne r0, r6, #0x3F
.Lqtd_fim:
    pop {r4, r5, r6, pc}
    .size coproc_fila_qtd, . - coproc_fila_qtd

    .ltorg @literais das funções acima

@recursos

@int coproc_bg_carrega(int alvo, const uint8_t *mapa)
@grava o tilemap inteiro: mapa[linha*40 + coluna], 1200 bytes (tile 0..255)
@alvo: 0 oculto, 1 visível, 2 ambos; retorno: 0 | -1..-4 | -6
    .global coproc_bg_carrega
    .type coproc_bg_carrega, %function
coproc_bg_carrega:
    CHECA r0, 3
    cmp r1, #0
    beq ret_invalido @mapa nulo
    push {r4, r5, r6, r7, r8, lr}
    mov r8, #OP_SET_TILE
    orr r8, r8, r0, lsl #30 @r8 = alvo | opcode (fixos)
    mov r5, r1 @r5 = próximo byte do mapa
    mov r6, #0 @r6 = linha
.Lcar_linha:
    mov r7, #0 @r7 = coluna
.Lcar_coluna:
    ldrb r1, [r5], #1 @tile
    orr r0, r8, r6, lsl #25 @linha [29:25]
    orr r0, r0, r7, lsl #19 @coluna [24:19]
    orr r0, r0, r1, lsl #6 @tile [13:6]
    bl executa
    cmp r0, #0
    bne .Lcar_fim
    add r7, r7, #1
    cmp r7, #40
    blo .Lcar_coluna
    add r6, r6, #1
    cmp r6, #30
    blo .Lcar_linha
    mov r0, #0
.Lcar_fim:
    pop {r4, r5, r6, r7, r8, pc}
    .size coproc_bg_carrega, . - coproc_bg_carrega

@background

@int coproc_bg_tile(int alvo, int linha, int coluna, int tile)
@SET_TILE: alvo 0..2, linha 0..29, coluna 0..39, tile 0..255
    .global coproc_bg_tile
    .type coproc_bg_tile, %function
coproc_bg_tile:
    CHECA r0, 3
    CHECA r1, 30
    CHECA r2, 40
    CHECA r3, 256
    mov ip, #OP_SET_TILE
    orr ip, ip, r3, lsl #6 @tile [13:6]
    orr ip, ip, r2, lsl #19 @coluna [24:19]
    orr ip, ip, r1, lsl #25 @linha [29:25]
    orr r0, ip, r0, lsl #30 @alvo [31:30]
    b executa @chamada de cauda
    .size coproc_bg_tile, . - coproc_bg_tile

@int coproc_bg_scroll(int x, int y)
@SET_BG_X + SET_BG_Y: posição absoluta do fundo, 0..255 cada
    .global coproc_bg_scroll
    .type coproc_bg_scroll, %function
coproc_bg_scroll:
    CHECA r0, 256
    CHECA r1, 256
    push {r4, lr}
    mov r4, r1 @r4 = y
    mov r1, #OP_SET_BG_X
    orr r0, r1, r0, lsl #6
    bl executa
    cmp r0, #0
    bne 1f
    mov r1, #OP_SET_BG_Y
    orr r0, r1, r4, lsl #6
    bl executa
1:
    pop {r4, pc}
    .size coproc_bg_scroll, . - coproc_bg_scroll

@int coproc_bg_move(int dx, int dy)
@scroll += (dx, dy), -256..255 cada (volta ao início depois de 255)
@MOVI r1, dx / MOVI r2, dy / MOV_BG r1, r2
    .global coproc_bg_move
    .type coproc_bg_move, %function
coproc_bg_move:
    CHECA_DELTA r0
    CHECA_DELTA r1
    push {r4, lr}
    ldr r4, =(W_RS1_RT2 | OP_MOV_BG)
    bl carrega_deltas @r1 = dx, r2 = dy no coprocessador
    cmp r0, #0
    moveq r0, r4
    bleq executa
    pop {r4, pc}
    .size coproc_bg_move, . - coproc_bg_move

@int coproc_bg_troca(void)
@SWAP_BG: troca o tilemap da tela (a <-> b) na próxima vsync e volta
@quando a troca aconteceu
    .global coproc_bg_troca
    .type coproc_bg_troca, %function
coproc_bg_troca:
    mov r0, #OP_SWAP_BG
    b executa
    .size coproc_bg_troca, . - coproc_bg_troca

@sprites

@int coproc_spr_mostra(int idx, int x, int y, int padrao, int prioridade)
@SPR_PAT + SPR_POS + SPR_CFG (liga, sem espelho)
@idx 0..31, x/y 0..511, padrao 0..31, prioridade 0..3 (5º arg., na pilha)
    .global coproc_spr_mostra
    .type coproc_spr_mostra, %function
coproc_spr_mostra:
    CHECA r0, 32
    CHECA r1, 512
    CHECA r2, 512
    CHECA r3, 32
    ldr ip, [sp] @prioridade
    CHECA ip, 4
    push {r4, r5, r6, r7, r8, lr}
    mov r4, r0 @idx
    mov r5, r1 @x
    mov r6, r2 @y
    mov r8, ip @prioridade
    mov r1, r3
    bl coproc_spr_padrao @SPR_PAT
    cmp r0, #0
    bne 1f
    mov r0, r4
    mov r1, r5
    mov r2, r6
    bl coproc_spr_pos @SPR_POS
    cmp r0, #0
    bne 1f
    mov r0, r4
    mov r1, #0
    mov r2, #0
    mov r3, r8
    bl coproc_spr_cfg @SPR_CFG
1:
    pop {r4, r5, r6, r7, r8, pc}
    .size coproc_spr_mostra, . - coproc_spr_mostra

@int coproc_spr_pos(int idx, int x, int y)
@SPR_POS: idx 0..31, x/y 0..511 (fora de 0..319 / 0..239 não aparece)
    .global coproc_spr_pos
    .type coproc_spr_pos, %function
coproc_spr_pos:
    CHECA r0, 32
    CHECA r1, 512
    CHECA r2, 512
    mov ip, #OP_SPR_POS
    orr ip, ip, r2, lsl #9 @y [17:9]
    orr ip, ip, r1, lsl #18 @x [26:18]
    orr r0, ip, r0, lsl #27 @idx [31:27]
    b executa
    .size coproc_spr_pos, . - coproc_spr_pos

@int coproc_spr_move(int idx, int dx, int dy)
@posição += (dx, dy), -256..255 cada
@MOVI r1, dx / MOVI r2, dy / SPR_MOV idx, r1, r2
    .global coproc_spr_move
    .type coproc_spr_move, %function
coproc_spr_move:
    CHECA r0, 32
    CHECA_DELTA r1
    CHECA_DELTA r2
    push {r4, lr}
    ldr r4, =(W_RS1_RT2 | OP_SPR_MOV)
    orr r4, r4, r0, lsl #18 @idx [22:18]
    mov r0, r1
    mov r1, r2
    bl carrega_deltas
    cmp r0, #0
    moveq r0, r4
    bleq executa
    pop {r4, pc}
    .size coproc_spr_move, . - coproc_spr_move

@int coproc_spr_padrao(int idx, int padrao)
@SPR_PAT: idx 0..31, padrao 0..31 (padrões gravados no .sof)
    .global coproc_spr_padrao
    .type coproc_spr_padrao, %function
coproc_spr_padrao:
    CHECA r0, 32
    CHECA r1, 32
    mov ip, #OP_SPR_PAT
    orr ip, ip, r1, lsl #6 @padrão [10:6]
    orr r0, ip, r0, lsl #27 @idx [31:27]
    b executa
    .size coproc_spr_padrao, . - coproc_spr_padrao

@int coproc_spr_cfg(int idx, int flip_h, int flip_v, int prioridade)
@SPR_CFG: liga o sprite, espelhamento (≠0 = sim) e prioridade 0..3
    .global coproc_spr_cfg
    .type coproc_spr_cfg, %function
coproc_spr_cfg:
    CHECA r0, 32
    CHECA r3, 4
    BOOL r1
    BOOL r2
    mov ip, #OP_SPR_CFG
    orr ip, ip, #(1 << 10) @en [10]
    orr ip, ip, r1, lsl #9 @flip h [9]
    orr ip, ip, r2, lsl #8 @flip v [8]
    orr ip, ip, r3, lsl #6 @prioridade [7:6]
    orr r0, ip, r0, lsl #27 @idx [31:27]
    b executa
    .size coproc_spr_cfg, . - coproc_spr_cfg

@int coproc_spr_esconde(int idx)
@SPR_HIDE: idx 0..31
    .global coproc_spr_esconde
    .type coproc_spr_esconde, %function
coproc_spr_esconde:
    CHECA r0, 32
    mov ip, #OP_SPR_HIDE
    orr r0, ip, r0, lsl #27
    b executa
    .size coproc_spr_esconde, . - coproc_spr_esconde

@polígonos

@int coproc_poly_desenha(int slot, int tipo, int x, int y, int tamanho, int cor)
@PLY_COR + PLY_ADJ + PLY_DRAW (liga o polígono)
@slot 0..3, tipo 0..5, x/y -256..255, tamanho 0..511 e cor 0..255 (pilha)
    .global coproc_poly_desenha
    .type coproc_poly_desenha, %function
coproc_poly_desenha:
    CHECA r0, 4
    CHECA r1, 6
    CHECA_DELTA r2
    CHECA_DELTA r3
    ldr ip, [sp] @tamanho
    CHECA ip, 512
    ldr ip, [sp, #4] @cor
    CHECA ip, 256
    push {r4, r5, r6, r7, r8, lr}
    mov r4, r0 @slot
    mov r5, r1 @tipo
    mov r6, r2 @x
    mov r7, r3 @y
    ldr r8, [sp, #24] @tamanho (acima dos 6 registradores salvos)
    ldr r1, [sp, #28] @cor
    bl coproc_poly_cor @PLY_COR
    cmp r0, #0
    bne 1f
    mov r0, r4
    mov r1, r8
    bl coproc_poly_tamanho @PLY_ADJ
    cmp r0, #0
    bne 1f
    mov r0, #OP_PLY_DRAW
    orr r0, r0, r4, lsl #30 @slot [31:30]
    orr r0, r0, r5, lsl #27 @tipo [29:27]
    lsl r1, r6, #23
    orr r0, r0, r1, lsr #5 @x & 0x1ff [26:18]
    lsl r1, r7, #23
    orr r0, r0, r1, lsr #14 @y & 0x1ff [17:9]
    bl executa
1:
    pop {r4, r5, r6, r7, r8, pc}
    .size coproc_poly_desenha, . - coproc_poly_desenha

@int coproc_poly_move(int slot, int dx, int dy)
@posição += (dx, dy), -256..255 cada
@MOVI r1, dx / MOVI r2, dy / PLY_MOV slot, r1, r2
    .global coproc_poly_move
    .type coproc_poly_move, %function
coproc_poly_move:
    CHECA r0, 4
    CHECA_DELTA r1
    CHECA_DELTA r2
    push {r4, lr}
    ldr r4, =(W_RS1_RT2 | OP_PLY_MOV)
    orr r4, r4, r0, lsl #18 @slot [19:18]
    mov r0, r1
    mov r1, r2
    bl carrega_deltas
    cmp r0, #0
    moveq r0, r4
    bleq executa
    pop {r4, pc}
    .size coproc_poly_move, . - coproc_poly_move

@int coproc_poly_cor(int slot, int cor)
@PLY_COR: slot 0..3, cor 0..255 (rrrgggbb, 0 = transparente)
    .global coproc_poly_cor
    .type coproc_poly_cor, %function
coproc_poly_cor:
    CHECA r0, 4
    CHECA r1, 256
    mov ip, #OP_PLY_COR
    orr ip, ip, r1, lsl #6 @cor [13:6]
    orr r0, ip, r0, lsl #30 @slot [31:30]
    b executa
    .size coproc_poly_cor, . - coproc_poly_cor

@int coproc_poly_tamanho(int slot, int tamanho)
@PLY_ADJ: slot 0..3, tamanho 0..511
    .global coproc_poly_tamanho
    .type coproc_poly_tamanho, %function
coproc_poly_tamanho:
    CHECA r0, 4
    CHECA r1, 512
    mov ip, #OP_PLY_ADJ
    orr ip, ip, r1, lsl #14 @tamanho [22:14]
    orr r0, ip, r0, lsl #23 @slot [24:23]
    b executa
    .size coproc_poly_tamanho, . - coproc_poly_tamanho

@int coproc_poly_esconde(int slot)
@PLY_HIDE: slot 0..3
    .global coproc_poly_esconde
    .type coproc_poly_esconde, %function
coproc_poly_esconde:
    CHECA r0, 4
    mov ip, #OP_PLY_HIDE
    orr r0, ip, r0, lsl #30
    b executa
    .size coproc_poly_esconde, . - coproc_poly_esconde

@camadas e prioridade

@int coproc_camadas(int bg, int spr, int poly)
@SET_LAYER: ≠0 liga a camada, 0 desliga
    .global coproc_camadas
    .type coproc_camadas, %function
coproc_camadas:
    BOOL r0
    BOOL r1
    BOOL r2
    mov ip, #OP_SET_LAYER
    orr ip, ip, r0, lsl #6 @fundo [6]
    orr ip, ip, r1, lsl #7 @sprites [7]
    orr r0, ip, r2, lsl #8 @polígonos [8]
    b executa
    .size coproc_camadas, . - coproc_camadas

@int coproc_prioridade(int sprite_sobre_poly)
@SET_PRI: ≠0 = sprite > polígono > fundo; 0 = polígono > sprite > fundo
    .global coproc_prioridade
    .type coproc_prioridade, %function
coproc_prioridade:
    BOOL r0
    mov ip, #OP_SET_PRI
    orr r0, ip, r0, lsl #6
    b executa
    .size coproc_prioridade, . - coproc_prioridade

@controle de quadro

@int coproc_quadro_fim(void)
@SWAP_FB: o quadro composto vai para a tela na próxima vsync, a instrução
@só termina quando a troca aconteceu (no máximo 1 quadro de espera)
    .global coproc_quadro_fim
    .type coproc_quadro_fim, %function
coproc_quadro_fim:
    mov r0, #OP_SWAP_FB
    b executa
    .size coproc_quadro_fim, . - coproc_quadro_fim

@int coproc_espera_vsync(void)
@WAIT_VS: espera a próxima borda de vsync
    .global coproc_espera_vsync
    .type coproc_espera_vsync, %function
coproc_espera_vsync:
    mov r0, #OP_WAIT_VS
    b executa
    .size coproc_espera_vsync, . - coproc_espera_vsync

@internos (não exportados)

@ret_invalido: parâmetro fora da faixa, retorna -6 sem enviar nada
@(só é usado antes de qualquer push)
ret_invalido:
    mvn r0, #5 @-6
    bx lr

@carrega_deltas: MOVI r1, r0 (dx) e MOVI r2, r1 (dy) no coprocessador
@retorno r0: 0 ou erro; preserva r4-r11
    .type carrega_deltas, %function
carrega_deltas:
    push {r4, lr}
    mov r4, r1 @r4 = dy
    lsl r0, r0, #16
    lsr r0, r0, #2 @(dx & 0xffff) << 14
    orr r0, r0, #W_MOVI_R1
    bl executa
    cmp r0, #0
    bne 1f
    lsl r0, r4, #16
    lsr r0, r0, #2 @(dy & 0xffff) << 14
    orr r0, r0, #W_MOVI_R2
    bl executa
1:
    pop {r4, pc}
    .size carrega_deltas, . - carrega_deltas

@executa: envia a instrução r0 e, fora do modo fila, espera terminar
@(valid = pulso de push; done = fifo vazia e busy = 0)
@no modo fila só enfileira: a instrução roda com coproc_passo
@retorno r0: 0 | -1 | -2 | -3 | -4 (ou o erro já guardado); preserva r4-r11
    .type executa, %function
executa:
    push {r4, r5, r6, lr}
    mov r4, r0 @r4 = palavra
    bl pega_base @r5 = base (ou r0 = -4)
    beq 2f
    ldr r1, =erro_hw
    ldr r0, [r1]
    cmp r0, #0
    bne 2f @erro anterior: não toca no hardware
    bl enfileira
    cmp r0, #0
    bne 1f
    ldr r0, [r5, #OFS_STATUS]
    tst r0, #ST_FILA
    movne r0, #0 @modo fila: fica na fifo
    bne 2f
    bl espera_fim
    cmp r0, #0
    beq 2f
1:
    ldr r1, =erro_hw
    str r0, [r1] @guarda o erro de sincronismo
2:
    pop {r4, r5, r6, pc}
    .size executa, . - executa

@enfileira: espera haver espaço na fifo (busy/full) e envia r4
@r5 = base, usa r6; retorno r0: 0 | -1 fifo cheia por 2 s | -3 halt
    .type enfileira, %function
enfileira:
    push {r6, lr}
    ldr r6, =TIMEOUT_POLLS @r6 = tentativas restantes
.Lenf_espaco:
    ldr r0, [r5, #OFS_STATUS]
    tst r0, #ST_HALT
    mvnne r0, #2 @-3: em halt a fila não anda
    bne .Lenf_fim
    tst r0, #ST_FULL
    beq .Lenf_escreve @tem espaço
    bl espera_100us
    subs r6, r6, #1
    bne .Lenf_espaco
    mvn r0, #0 @-1: fifo continua cheia
    b .Lenf_fim
.Lenf_escreve:
    bl envia_palavra
    mov r0, #0
.Lenf_fim:
    pop {r6, pc}
    .size enfileira, . - enfileira

@espera_fim: espera fifo vazia e busy = 0 (só busy não basta: logo após o
@push a instrução pode estar ainda na fifo com busy = 0)
@r5 = base, usa r6; retorno r0: 0 | -2 timeout | -3 halt
    .type espera_fim, %function
espera_fim:
    push {r6, lr}
    ldr r6, =TIMEOUT_POLLS
.Lesp_loop:
    ldr r0, [r5, #OFS_STATUS]
    tst r0, #ST_HALT
    mvnne r0, #2 @-3
    bne .Lesp_fim
    and r1, r0, #(ST_EMPTY | ST_BUSY)
    cmp r1, #ST_EMPTY @vazia e não ocupado?
    moveq r0, #0
    beq .Lesp_fim
    bl espera_100us
    subs r6, r6, #1
    bne .Lesp_loop
    mvn r0, #1 @-2
.Lesp_fim:
    pop {r6, pc}
    .size espera_fim, . - espera_fim

@pega_base: r5 = pio_base, se não iniciado: r0 = -4 e z = 1
@não altera r4
    .type pega_base, %function
pega_base:
    ldr r5, =pio_base
    ldr r5, [r5]
    cmp r5, #0
    mvneq r0, #3 @-4
    bx lr
    .size pega_base, . - pega_base

@envia_palavra: escreve r4 em pio_cmd_data e dá o pulso de
@push 0 -> 1 -> 0, r5 = base dos pios, usa r0
@dsb depois de cada escrita: garante a ordem dado -> push e que a
@escrita chegou ao pio
@2 leituras de status com push = 1: mantêm o pulso por centenas de
@ns (o fpga precisa de ~20 ns) e, ao voltar, o comando já foi
@capturado pelo detector de borda
    .type envia_palavra, %function
envia_palavra:
    str r4, [r5, #OFS_DATA] @pio_cmd_data = palavra
    dsb
    mov r0, #1
    str r0, [r5, #OFS_PUSH] @push = 1 (borda de subida)
    dsb
    ldr r0, [r5, #OFS_STATUS] @atraso: segura o pulso
    ldr r0, [r5, #OFS_STATUS]
    mov r0, #0
    str r0, [r5, #OFS_PUSH] @push = 0
    dsb
    bx lr
    .size envia_palavra, . - envia_palavra

@espera_100us: nanosleep({0, 100000}, NULL), usa r0, r1
    .type espera_100us, %function
espera_100us:
    push {r7, lr}
    ldr r0, =espera_ts
    mov r1, #0
    mov r7, #SYS_NANOSLEEP
    svc #0
    pop {r7, pc}
    .size espera_100us, . - espera_100us

    .ltorg @literais dos ldr =

    .section .note.GNU-stack,"",%progbits
