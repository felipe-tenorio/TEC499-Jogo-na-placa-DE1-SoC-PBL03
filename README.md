<div align="center">
<h1 align="center">
 TEC499-Jogo-na-placa-DE1-SoC-PBL03
</h1>
<h3 align="center">Bom Bavi — Jogo em C no Coprocessador FPGA</h3>
</div>

<div align="center">
 <figure>
  <img src="Docs/tela_inicial.jpg" width="600px"/>
  <figcaption>
    <p align="center">
     <b>Figura 1</b> - Tela inicial do jogo Bom Bavi no monitor VGA
    </p>
  </figcaption>
 </figure>
</div>

## Descrição do Projeto
<details>
  <summary>Descrição</summary>

  Esse repositório mostra o resultado da última etapa de implementação de um jogo na placa **DE1-SoC**. Na primeira etapa foi desenvolvido o núcleo gráfico em FPGA (background, sprites e polígonos no VGA). Na segunda, esse núcleo virou um **coprocessador gráfico programável**, com ISA própria de 32 bits, e foi criado o driver em **Assembly ARM** que envia as instruções pelo barramento MMIO.

  Nesta terceira etapa foi entregue o produto final: o jogo **BomBavi**, com todo a lógica escrita na **linguagem C** e executado no processador ARM (HPS) da placa sob Linux. É um jogo de arena no estilo Bomberman para dois jogadores, **BA (Bahia)** contra **VI (Vitória)**. A aplicação implementa a lógica do jogo como máquina de estados, lê o teclado e os controles USB conectados à placa e monta a cena **somente pela API do driver**. A CPU não desenha nenhum pixel: toda a imagem é gerada pelo coprocessador a partir dos comandos da ISA.

  O sistema é organizado em três camadas, e cada uma só conversa com a de baixo:
  - **Aplicação do jogo:** lógica, máquina de estados, placar, entrada e composição da cena;
  - **Driver (Assembly ARM):** mapeamento MMIO, montagem e envio das instruções, sincronização (valid, busy, done) e status;
  - **Coprocessador gráfico (FPGA):** execução da ISA e geração contínua do sinal VGA.

  Recursos utilizados nesta terceira etapa:
  - Placa Terasic DE1-SoC Board com FPGA Cyclone V SoC 5CSEMA5F31C6 (HPS ARM Cortex-A9 dual-core);
  - Linux embarcado no HPS;
  - Quartus Prime 25.1std.0 Lite Edition e Platform Designer (Qsys);
  - Linguagem C (C99, POSIX threads), Assembly ARMv7 e Verilog;
  - Teclado USB e controles USB (DualShock 4, GameSir ou compatíveis), monitor VGA.


<details>
  <summary><h2>Requisitos da 3º Etapa</h2></summary>

  - Desenvolver a aplicação do jogo em **C**, executada no ARM (HPS) da DE1-SoC sob Linux;
  - Organizar o sistema em três camadas: **aplicação (C)**, **driver (Assembly ARM)** e **coprocessador (FPGA)**;
  - Acessar o coprocessador **exclusivamente pelo driver** (MMIO), sem bibliotecas gráficas de terceiros e sem desenho por pixel no processador;
  - Expor no driver uma **API estável**, respeitando a convenção de chamadas do ARM;
  - Implementar a mecânica do jogo com **pontuação** e **dificuldade**;
  - Estruturar a lógica como **máquina de estados**: abertura, menu, partida, pausa e fim de jogo;
  - Ler **teclado** ou **mouse USB** conectados à placa;
  - Manter a lógica a no mínimo **30 atualizações de quadro por segundo** e responder a comandos em no máximo **100 ms**;
  - Manter a imagem estável, sem perda de sincronismo;
  - Preservar a compatibilidade com a ISA caso o coprocessador seja ajustado;
  - Demonstrar o jogo na placa e executar os cenários de teste definidos.
</details>

<details>
<summary><h2>Requisitos funcionais e não funcionais</h2></summary>

### Requisitos do Sistema

Requisito | Situação | Onde está
:--- | :---: | :---
Tela de abertura e menu inicial | Atendido | `screens.c`, `game.c` (`ST_ABERTURA`, `ST_MENU`)
Partida com movimentação dos jogadores | Atendido | `game.c`, `object.c` (`obj_move`)
Pontuação (placar de vitórias BA × VI, vidas e relógio no HUD) | Atendido (adaptado) | `game.c`, `map.c`
Progressão de dificuldade (mapa encolhe a cada 30 s, HUD pisca) | Atendido | `game.c` (`encolher`)
Eliminação de agrupamentos (explosões em cruz destroem blocos, com reação em cadeia) | Atendido (adaptado) | `game.c` (`detonar`)
Pausa e reinício da partida | Atendido | `game.c` (`ST_PAUSE`, `start_match`)
Fim de jogo com placar final | Atendido | `game.c`, `screens.c` (`ST_FIM_BA`, `ST_FIM_VI`, `ST_FIM_EMPATE`)
Máquina de estados | Atendido | `game.h` (`GState`), `game.c`
Leitura do teclado USB | Atendido | `input_usb.c` (evdev)
Leitura de controles USB (até 2, um por jogador) | Atendido (extra) | `input_usb.c` (evdev)
Leitura do mouse USB | **Não atendido** | — (ver [Funcionalidades não atendidas](#funcionalidades-não-atendidas))
Cena montada só pela API do driver | Atendido | `map.c`, `object.c`, `screens.c`
API do driver em Assembly com valid/busy/done e comandos inválidos | Atendido | `coproc_driver.s`, `coproc_driver.h`
Carregamento de recursos pela API | Atendido | `coproc_bg_carrega` (tilemap); padrões e paleta vêm dos `.mif`
Medição de desempenho (UPS, FPS, latência e CPU) | Atendido | `perf.c`

### Requisitos de Desempenho

Requisito | Meta | Situação
:--- | :---: | :---
Taxa de atualização da lógica | ≥ 30 Hz | Atendido: 30,0 Hz na pior janela de 1 s (medido no PC)
Resposta a um comando de entrada | ≤ 100 ms | Atendido: máximo de 54,2 ms (pior caso medido no PC)
Pixels desenhados pela CPU | 0 | Atendido
Imagem estável, sem tearing | — | Atendido (frame buffer duplo, troca na VSYNC)
Bibliotecas gráficas de terceiros | Nenhuma | Atendido
Bibliotecas de entrada de terceiros | Nenhuma | Atendido (só `<linux/input.h>`, sem libusb ou libinput)
Compatibilidade com a ISA do Problema 2 | Preservada | Atendido (só os `.mif` foram refeitos)
Convenção de chamadas ARM (AAPCS) | — | Atendido
Testes automáticos sem a placa | — | Atendido: 137 verificações em 4 suítes

</details>

<details>
<summary><h2>Estrutura proposta e decisões tomadas</h2></summary>

### Visão geral da arquitetura

A aplicação em C não conhece os detalhes do coprocessador. Ela só chama as funções `coproc_*()` do driver, que montam a palavra de 32 bits da ISA e a enviam pela ponte *lightweight* HPS→FPGA. O coprocessador executa a instrução e o compositor gera o VGA continuamente.

<div align="center">
 <figure>
  <img src="Docs/arquitetura.png" width="750px"/>
  <figcaption>
    <p align="center">
     <b>Figura 2</b> - Arquitetura integrada em três camadas
    </p>
  </figcaption>
 </figure>
</div>

Regras seguidas em todo o projeto:
- cada camada só enxerga a de baixo;
- nenhuma biblioteca gráfica de terceiros e nenhum desenho por pixel na CPU;
- teclado e controles lidos pela API nativa do Linux (evdev);
- somente a thread gráfica chama o driver.

### Três threads

A aplicação usa três threads, uma para cada parte do sistema:

<div align="center">
 <figure>
  <img src="Docs/diagrama_blocos.png" width="750px"/>
  <figcaption>
    <p align="center">
     <b>Figura 3</b> - Diagrama em blocos da lógica do jogo
    </p>
  </figcaption>
 </figure>
</div>

Thread | Papel | Implementação
:--- | :--- | :---
`thread_entrada` | Lê teclados e controles | `poll()` de 10 ms em `/dev/input/event*`; atualiza as máscaras de teclas sob `key_mtx` e guarda o carimbo de tempo do kernel para medir a latência
`thread_jogo` | Lógica a 30 Hz | `clock_nanosleep` com tempo **absoluto** (não acumula atraso); a cada quadro: `game_update()` sob `jogo_mtx` e sinaliza a thread gráfica
`thread_grafica` | Envia a cena ao coprocessador | espera o quadro novo (`cond_timedwait` ≤ 50 ms), chama `game_draw()` e, **fora do mutex**, `coproc_quadro_fim()` (`SWAP_FB`)

Essa divisão foi escolhida porque:
- a espera da VSYNC no `SWAP_FB` pode durar até ~33 ms; se fosse feita na thread da lógica, os 30 Hz não seriam mantidos;
- a thread de entrada responde em poucos milissegundos, independente do ritmo da lógica;
- o relógio absoluto faz com que um quadro atrasado não empurre os seguintes.

### Sincronização entre threads

Mecanismo | O que protege ou faz
:--- | :---
`jogo_mtx` (mutex) | Estado do jogo entre `game_update()` e `game_draw()`
`novo_quadro` (variável de condição) | A lógica acorda a thread gráfica; o timeout de 50 ms evita bloqueio eterno
`key_mtx` (mutex) | Máscaras de teclas e de controles entre a entrada e a lógica
mutex do `perf` | Medições de latência, UPS, FPS e CPU
`running` (`__sync_*`) | Parada atômica por Ctrl+C, SIGTERM ou opção SAIR
`SWAP_FB` fora do mutex | A espera da VSYNC não trava a lógica

### Máquina de estados

A lógica é uma máquina de estados (`enum GState` + `switch` em `game.c`). A cada quadro, `game_update()` consulta o estado atual e aplica apenas as regras dele.

<div align="center">
 <figure>
  <img src="Docs/estados.png" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 5</b> - Diagrama de estados do jogo
    </p>
  </figcaption>
 </figure>
</div>

- **ABERTURA:** tela animada (fogos, confetes e logo); só a confirmação avança;
- **MENU:** opções JOGAR e SAIR, com seta animada; cima/baixo navegam e a confirmação escolhe;
- **JOGO:** intro de 75 quadros (quatro bombas explodem) e depois a partida;
- **PAUSE:** painel CONTINUAR / SAIR sobre o mapa congelado;
- **FIM_BA / FIM_VI / FIM_EMPATE:** troféu sobre o vencedor, placar atualizado e confete.

Perder uma vida não muda o estado: a função `new_round()` começa uma nova rodada e o estado continua `ST_JOGO`.

### Mecânica da partida

- **Arena:** grade lógica de 20 × 15 células de 16 × 16 px (no hardware, 40 × 30 tiles de 8 × 8), com o HUD nas linhas de cima (vidas, relógio e placar);
- **Jogadores:** 3 vidas, hitbox de 12 × 12 dentro do sprite de 16 × 16, passo de 4 px e "ajuda de quina" de 6 px para entrar nos corredores;
- **Bombas:** 1 por jogador, pavio de 90 quadros (~3 s), explosão em cruz com alcance 1 (alcance 2 com o item de fogo) e **reação em cadeia** ao atingir outra bomba;
- **Blocos e itens:** cerca de 60 % das células candidatas viram blocos destrutíveis a cada rodada. Sob os blocos podem estar: fogo extra (8 %), vida extra (4 %) e chute (10 %);
- **Chute:** com o item, a bomba voa em arco por 12 quadros na direção do adversário;
- **Dificuldade:** a rodada dura 03:00 e, a cada 30 s, o mapa **encolhe um anel** de paredes (até 5). Quem estiver no anel perde uma vida. O HUD pisca 3 s antes de cada encolhimento e nos últimos 10 s;
- **Fim:** quando um jogador chega a 0 vidas ou o tempo zera. Vence quem tiver mais vidas; o placar BA × VI é mantido entre as partidas.

### Mapa e desenho "dirty"

O mapa (`map.c`) guarda o terreno em matrizes 20 × 15 e uma cópia do que **já está** no hardware. A cada quadro só os tiles que mudaram são enviados com `coproc_bg_tile`. Os sprites usam *dirty flags* por campo (posição, padrão, espelhamento): a lógica só marca o que mudou e a thread gráfica envia apenas isso.

Essa decisão foi tomada porque a tela tem 1.200 tiles e a FIFO do coprocessador só tem 32 posições. Redesenhar tudo a cada quadro saturaria o barramento; com o desenho *dirty*, um quadro típico envia poucas instruções.

### Entrada: teclado e controles USB

A entrada usa **evdev** (`<linux/input.h>`), a interface nativa do Linux, sem bibliotecas externas. A cada 2 s o jogo procura dispositivos novos em `/dev/input/event*`, o que permite ligar ou desligar teclados e controles com o jogo rodando.

A distribuição dos jogadores é refeita sempre que um controle é ligado ou desligado:

Situação | BA | VI
:--- | :---: | :---:
Nenhum controle | Teclado (WASD) | Teclado (setas)
1 controle + teclado | Teclado (WASD) | Controle
2 controles | 2º controle ligado | 1º controle ligado
1 controle, sem teclado | — (o terminal pede um teclado ou outro controle) | Controle

O controle aciona as **mesmas ações** do teclado. Por isso os menus funcionam com ele sem nenhuma mudança na main (`game.c`). O mapeamento é feito pela **posição** dos botões, então qualquer controle no formato do DualShock 4 funciona. O arquivo escolhe um perfil conforme o driver do kernel (posicional, Xbox ou numerado).

<div align="center">
 <figure>
  <img src="Docs/controle_ds4.png" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 5</b> - Mapeamento do controle (referência: DualShock 4)
    </p>
  </figcaption>
 </figure>
</div>

#### Mapeamento dos botões

Botão (DualShock 4) | Posição | Na partida | Nos menus | Código evdev (kernel novo) | Código evdev (kernel antigo)
:--- | :---: | :---: | :---: | :---: | :---:
Setas | D-pad | Movimento | Navegar | `ABS_HAT0X` / `ABS_HAT0Y` | `ABS_HAT0X` / `ABS_HAT0Y`
Quadrado | Esquerda | Bomba | Confirmar | `BTN_WEST` (0x134) | 0x130 (botão 1)
Bolinha | Direita | Chute | — | `BTN_EAST` (0x131) | 0x132 (botão 3)
Triângulo | Em cima | Pausa | Abre/fecha a pausa | `BTN_NORTH` (0x133) | 0x133 (botão 4)
X, L1, L2, R1, R2, Share, Options, PS, touchpad e analógicos | — | Ignorados | Ignorados | — | —

#### Do botão ao jogo

A tradução acontece em duas etapas, dentro de `input_usb.c`:
1. **Código físico → ação do controle:** na thread de entrada, `pad_event()` converte o evento do kernel (`EV_KEY` ou `EV_ABS`) em uma ação genérica (`PB_BOMB`, `PB_LEFT`...), sem saber de quem é o controle;
2. **Ação do controle → ação do jogo:** `pad_set()` traduz a ação para o jogador dono do controle (`K_P2_BOMB` para o VI, `K_P1_BOMB` para o BA) e registra, como no teclado.

A cada quadro, `input_usb_apply()` junta teclado e controles na struct `Input`. Com isso, o controle segue as mesmas regras do teclado (passo a cada 2 quadros quando segurado, bomba/chute/pausa só no instante do aperto) e mede a latência pelo mesmo caminho do `perf.c`. Trocar um controle de jogador não exige mudar nenhum mapeamento: só a etapa 2 muda.

#### Detecção e perfis de botões

Ao abrir cada `/dev/input/event*`, o jogo pergunta ao kernel o que o dispositivo sabe fazer. Se tem botões de gamepad (códigos 0x120 a 0x13e), é um controle; se tem as letras ou as setas, é um teclado. O resto (mouse, touchpad e sensores de movimento do DS4) é ignorado.

Cada driver do kernel numera os botões de um jeito. Por isso, ao abrir um controle, `setup_pad()` escolhe um **perfil** pelo fabricante e pelos botões que o dispositivo informa:

Perfil | Quando é escolhido | Bomba | Chute | Pausa
:--- | :--- | :---: | :---: | :---:
Posicional | Sony com o driver `hid-sony` / `hid-playstation` (DS4, DualSense) | `BTN_WEST` | `BTN_EAST` | `BTN_NORTH`
Xbox | Demais controles: driver `xpad` (Xbox, GameSir em X-input) e modo Android | `BTN_X` (0x133) | `BTN_B` (0x131) | `BTN_Y` (0x134)
Numerado | Sony com `hid-generic` (kernel antigo) e joysticks HID genéricos | botão 1 | botão 3 | botão 4

O perfil Xbox existe porque o driver `xpad` usa o **nome da letra** e não a posição: ele envia `BTN_X` (o mesmo número de `BTN_NORTH`) para o X, que fica à esquerda. Sem esse perfil, a bomba e a pausa ficariam trocadas na GameSir. Se a detecção errar em algum controle, a variável `JOGO_CONTROLE_PERFIL` força o perfil.

As setas também chegam de formas diferentes conforme o controle, e as três são tratadas: eixo `ABS_HAT0X/Y` (a maioria, incluindo o DS4), botões `BTN_DPAD_*` ou `BTN_TRIGGER_HAPPY1..4` (alguns controles com `xpad`). O analógico esquerdo está **desligado** (`#define PAD_ANALOGICO 0`), então só as setas movem; trocando para 1, ele também passa a mover a partir da metade do curso.

#### Regras de uso

- Ao trocar a distribuição dos jogadores, as teclas do jogador que foi para o controle passam a ser ignoradas no teclado (as setas). Quem está no teclado não mexe no boneco do outro, e a tecla **P** sempre pausa;
- Se o controle do VI for desligado, o controle que sobrou passa a ser do VI e o BA volta ao teclado. Caso seja reconhecido um terceiro controle (o que não é possível fisicamente, pois a placa só ter 2 entradas usb), ele é ignorado;
- O terminal mostra cada dispositivo aberto, com o perfil e os códigos escolhidos, e o modo atual (por exemplo, `[input] modo: BA no teclado, VI no controle`). Com 1 controle e nenhum teclado, o aviso pedindo um teclado ou outro controle se repete a cada 10 s.

### Ajustes no coprocessador

A ISA do Problema 2 foi mantida sem alterações. Para o jogo, só foram refeitos os arquivos de inicialização das memórias de vídeo (`padroes_tiles.mif`, `padroes_sprites.mif`, `paleta.mif`, `tilemap_a.mif` e `tilemap_b.mif`) com os gráficos do Bom Bavi, e o projeto foi sintetizado novamente.

</details>

<details>
 <summary><h2>Análise de Desempenho</h2></summary>

O módulo `perf.c` mede o desempenho durante toda a execução e imprime um resumo no terminal ao sair:
- **UPS:** quantos `game_update()` rodaram em cada janela de 1 s;
- **FPS:** quantos quadros novos foram apresentados (`SWAP_FB`);
- **Latência entrada → lógica** e **entrada → tela:** do carimbo de tempo do kernel na tecla ou no botão até o quadro de lógica que a processou e até o `SWAP_FB` que a mostrou;
- **CPU:** uso total do sistema, lido de `/proc/stat` em janelas de 1 s.

Exemplo do resumo impresso ao sair:

```
================ DESEMPENHO (execucao inteira) ================
 Logica : pior janela de 1 s = 30.0 Hz | intervalo med 33.31 ms, max 33.76 ms
 CPU    : med 1.0%  min 0.0%  max 1.9% (janelas de 1 s)
 Teclas : 16 medidas
   entrada -> logica : min 2.8  med 18.6  max 32.5 ms
   entrada -> tela   : min 4.8  med 23.0  max 44.0 ms  (0 acima de 100 ms)
 Requisito >= 30 atualizacoes/s : OK
 Requisito resposta <= 100 ms    : OK
===============================================================
```

### Resultados

Métrica | Meta | Resultado (PC, coprocessador simulado) | Resultado (DE1-SoC)
:--- | :---: | :---: | :---:
Lógica (pior janela de 1 s) | ≥ 30 Hz | 30,0 Hz | *(preencher)*
Vídeo (quadros novos por segundo) | — | 30 FPS | *(preencher)*
Latência entrada → tela (VSYNC 60 Hz) | ≤ 100 ms | média 19,4 ms · máx. 38,8 ms | *(preencher)*
Latência entrada → tela (VSYNC 30 Hz) | ≤ 100 ms | média 35,6 ms · máx. 54,2 ms | *(preencher)*
Uso de CPU (sistema inteiro) | — | 0,2 % a 2,3 % (varia com a máquina) | *(preencher)*

> Os resultados do PC vêm do `make bench`: as três threads reais rodam com um coprocessador simulado, uma VSYNC simulada e um "robô" que aperta teclas. Os campos *(preencher)* devem receber os valores do resumo impresso pelo jogo na placa durante a demonstração.

**Por que o pior caso fica abaixo de 100 ms:** a tecla é lida quase na hora (poll de 10 ms acordado pelo evento), espera no máximo um quadro de lógica (33,3 ms) e no máximo uma VSYNC (16,7 ms a 60 Hz). Somando, o pior caso fica em torno de 50–67 ms.

**Por que 30 FPS se o monitor roda a 60 Hz:** a thread gráfica só desenha quando a lógica produz um quadro novo. Como a lógica roda a 30 Hz, a tela recebe 30 imagens novas por segundo; redesenhar o mesmo estado não traria ganho.

**Uso de CPU:** o valor é do sistema inteiro, não só do jogo. Por isso varia conforme o que mais estiver rodando no Linux da placa. As threads passam a maior parte do tempo dormindo (`poll`, `clock_nanosleep` e espera da VSYNC).

### Gargalos identificados

- **Envio instrução a instrução pelo PIO:** cada instrução exige 3 acessos MMIO (dado, push = 1, push = 0) e a consulta ao status; o desenho *dirty* foi a forma de manter o tráfego baixo;
- **FIFO de 32 posições:** limita quantos tiles e sprites podem mudar em um único quadro sem espera;
- **Espera da VSYNC no `SWAP_FB`:** bloqueia a thread gráfica por até ~33 ms, o que exigiu separar a lógica em outra thread.

### Limitações

- Mouse USB não implementado;
- A API do driver carrega o tilemap, mas os padrões de tiles, os sprites e a paleta vêm dos `.mif` gravados na síntese;
- Os polígonos estão disponíveis na API, mas a partida usa apenas tiles e sprites;
- Controles genéricos baratos (modo DirectInput) podem ter a ordem dos botões diferente e precisar de ajuste (`JOGO_CONTROLE_PERFIL`).

### Melhorias possíveis

- Implementar o mouse pelo mesmo caminho do evdev, por exemplo para navegar nos menus;
- Adicionar ao driver funções de carga de padrões e de paleta usando a instrução `WR_RAM`, que já existe na ISA;
- Substituir os PIOs por uma interface Avalon-MM com escrita direta na FIFO, ou por DMA, removendo o gargalo de envio;
- Gerar uma interrupção para o ARM no fim de cada quadro, evitando a consulta contínua ao status.

</details>
</details>

## Estrutura Implementada

<details>
<summary>Organização do repositório</summary>

```
├── Jogo/                    aplicação em C + driver em Assembly
│   ├── main.c               threads, sinais, inicialização e encerramento
│   ├── game.c / .h          máquina de estados, regras, bombas, fogo, itens, encolhimento, HUD
│   ├── level.c / .h         fase em texto → grade 20×15; sorteio dos blocos
│   ├── screens.c / .h       abertura, menu, fim e efeitos de tela
│   ├── map.c / .h           grade 20×15, colisão, tiles dirty, texto no HUD
│   ├── object.c / .h        sprites com hitbox; envio dirty ao hardware
│   ├── input.c / .h         interface de entrada usada pela lógica
│   ├── input_usb.c / .h     teclado e controles USB via evdev
│   ├── perf.c / .h          UPS, FPS, latência e CPU
│   ├── assets.h, tiles_data.h, screens_data.h   constantes de tiles, padrões e telas
│   ├── coproc_driver.s      driver em Assembly ARM
│   ├── coproc_driver.h      API do driver para o C
│   ├── Makefile             build na placa, cross-compilação e testes
│   └── tests/               testes no PC (driver falso) e benchmark
├── Coprocessador/           projeto Quartus (ghrd_top, rtl/, testbenches/, .mif)
└── Docs/                    figuras e documentação (API, controles, documentação técnica)
```

</details>

<details>
<summary>Módulos da aplicação</summary>

Arquivo | Função
:--- | :---
`main.c` | Instala os tratadores de sinal, inicia driver, entrada e `perf`, cria as três threads e encerra tudo ao sair
`game.c` | Núcleo do jogo: máquina de estados, regras, bombas, fogo, itens, encolhimento, HUD, intro e efeitos
`level.c` | Converte a fase escrita em texto (`.` grama, `#` parede, `+` bloco, `?` candidato a bloco, `1`/`2` spawns) na grade do mapa
`screens.c` | Telas de abertura, menu e fim, desenhadas com tiles, e efeitos (fogos, confete, troféu)
`map.c` | Mapa em grade, colisão por camadas, desenho *dirty* dos tiles e texto do HUD
`object.c` | Objetos com hitbox, movimento pixel a pixel com "ajuda de quina" e envio *dirty* dos sprites
`input.c` | Entrega à lógica a struct `Input` de cada quadro
`input_usb.c` | Leitura de teclados e controles por evdev, mapeamento dos botões e distribuição dos jogadores
`perf.c` | Medição de UPS, FPS, latências e CPU; resumo no terminal ao sair
`coproc_driver.s` | Driver em Assembly: `mmap` da ponte, validação dos parâmetros, montagem da palavra e protocolo de envio

Ordem de grandeza: cerca de 3 mil linhas de C (9 arquivos `.c`) e 964 linhas de Assembly ARM.

</details>

## O Jogo

<details>
<summary>Controles</summary>

Ação | BA (teclado) | VI (teclado) | Controle (BA ou VI)
:--- | :---: | :---: | :---:
Mover / navegar nos menus | W A S D | Setas | Setas (D-pad)
Bomba / confirmar | B | Enter | Quadrado (X na GameSir/Xbox)
Chute (com o item) | V | Shift | Bolinha (B na GameSir/Xbox)
Pausa | P | P | Triângulo (Y na GameSir/Xbox)

- Segurar uma direção anda um passo a cada 2 quadros; com duas direções seguradas vale a última (sem diagonal);
- Bomba, chute e pausa valem só no instante do aperto;
- Com um jogador no controle, as teclas dele no teclado são ignoradas; a tecla **P** sempre pausa;
- Para sair: opção **SAIR** no menu ou **Ctrl+C** no terminal.

</details>

## API do Driver

<details>
<summary>Convenções e códigos de retorno</summary>

O driver (`coproc_driver.s`) expõe **29 funções** declaradas em `coproc_driver.h`. Todas seguem a convenção **AAPCS** do ARM: os quatro primeiros argumentos vão em `r0`–`r3`, os demais na pilha, o retorno volta em `r0`, e `r4`–`r11` são preservados. Isso permite que o C chame o Assembly diretamente.

Restrições de uso:
- `coproc_init()` deve ser chamada primeiro e exige `sudo` (acesso a `/dev/mem`);
- a API **não é reentrante**: deve ser usada por uma única thread (no jogo, a thread gráfica);
- parâmetros fora da faixa são recusados **antes** de qualquer envio (`-6`);
- os erros de sincronismo (`-1`, `-2` e `-3`) ficam guardados: as funções seguintes devolvem o mesmo erro sem tocar no hardware até `coproc_reset()`. Assim o jogo não trava 2 s a cada chamada.

Código | Constante | Significado
:---: | :--- | :---
`0` | `COPROC_OK` | Sucesso
`-1` | `COPROC_ERR_FIFO_CHEIA` | FIFO cheia por 2 s
`-2` | `COPROC_ERR_TIMEOUT` | A instrução não terminou em 2 s
`-3` | `COPROC_ERR_HALT` | Coprocessador em `HALT` (use `coproc_reset`)
`-4` | `COPROC_ERR_NAO_INIT` | `coproc_init()` não foi chamada
`-5` | `COPROC_ERR_HW` | O `.sof` gravado não reconhece o comando `CTRL`
`-6` | `COPROC_ERR_INVALIDO` | Parâmetro fora da faixa: nada é enviado

Limites do hardware: tela de 320 × 240, tilemap de 40 × 30 (tiles 8 × 8), 32 sprites de 16 × 16 com 32 padrões, 4 polígonos de 6 formatos e FIFO de 32 instruções.
<hr>
</details>

<details>
<summary>Funções</summary>

Grupo | Função | Parâmetros e faixas | O que faz
:--- | :--- | :--- | :---
Controle | `coproc_init()` | — | Abre `/dev/mem`, mapeia a ponte, confere o `.sof` e faz reset total
Controle | `coproc_close()` | — | Desfaz o mapeamento
Controle | `coproc_status()` | — | Lê o `pio_status` (0..255) ou `-4`
Controle | `coproc_espera()` | — | Espera a FIFO esvaziar e `busy = 0`
Controle | `coproc_reset(total)` | `0` só a ISA; `≠0` também os gráficos | Reset por software e limpeza dos erros guardados
Controle | `coproc_ctrl(cmd)` | `1..7` | Comando `CTRL` genérico (vale na hora)
Controle | `coproc_modo_fila(on)` | `0` / `1` | Liga ou desliga o modo fila
Controle | `coproc_passo()` | — | Executa 1 instrução da fila e espera
Controle | `coproc_fila_qtd()` | — | Quantidade de instruções na FIFO (0..32)
Recursos | `coproc_bg_carrega(alvo, mapa)` | alvo `0` oculto, `1` visível, `2` ambos; `mapa` com 1.200 bytes | Carrega o tilemap inteiro
Background | `coproc_bg_tile(alvo, linha, coluna, tile)` | linha `0..29`, coluna `0..39`, tile `0..255` | Escreve 1 tile
Background | `coproc_bg_scroll(x, y)` | `0..255` | Scroll absoluto
Background | `coproc_bg_move(dx, dy)` | `-256..255` | Scroll relativo
Background | `coproc_bg_troca()` | — | Troca o tilemap A ↔ B na VSYNC
Sprites | `coproc_spr_mostra(idx, x, y, padrao, prioridade)` | idx `0..31`, x/y `0..511`, padrão `0..31`, prioridade `0..3` | Posiciona e liga o sprite
Sprites | `coproc_spr_pos(idx, x, y)` | x/y `0..511` | Posição absoluta
Sprites | `coproc_spr_move(idx, dx, dy)` | `-256..255` | Movimento relativo
Sprites | `coproc_spr_padrao(idx, padrao)` | padrão `0..31` | Troca o desenho
Sprites | `coproc_spr_cfg(idx, flip_h, flip_v, prioridade)` | flips `0/1`, prioridade `0..3` | Liga, espelha e define a prioridade
Sprites | `coproc_spr_esconde(idx)` | idx `0..31` | Desliga o sprite
Polígonos | `coproc_poly_desenha(slot, tipo, x, y, tamanho, cor)` | slot `0..3`, tipo `0..5`, cor RGB332 | Desenha e liga o polígono
Polígonos | `coproc_poly_move(slot, dx, dy)` | `-256..255` | Movimento relativo
Polígonos | `coproc_poly_cor(slot, cor)` | `RRRGGGBB` | Troca a cor
Polígonos | `coproc_poly_tamanho(slot, tamanho)` | `0..511` | Troca o tamanho
Polígonos | `coproc_poly_esconde(slot)` | slot `0..3` | Desliga o polígono
Camadas | `coproc_camadas(bg, spr, poly)` | `≠0` = ligada | Liga ou desliga cada camada
Camadas | `coproc_prioridade(sprite_sobre_poly)` | `≠0`: sprite na frente | Prioridade entre sprites e polígonos
Quadro | `coproc_quadro_fim()` | — | `SWAP_FB`: volta com o quadro novo na tela
Quadro | `coproc_espera_vsync()` | — | `WAIT_VS`: espera a próxima VSYNC

<hr>
</details>

<details>
<summary>Comunicação com a FPGA</summary>

O driver abre `/dev/mem` e faz `mmap` da ponte *lightweight* HPS→FPGA em `0xFF200000`. Três PIOs ligam o software ao hardware:

Endereço | Nome | Direção | Função
:---: | :--- | :---: | :---
`+0x10010` | PIO_CMD_DATA | ARM → FPGA | Palavra de 32 bits da instrução
`+0x10020` | PIO_CMD_PUSH | ARM → FPGA | Borda de subida (0 → 1) envia a palavra (*valid*)
`+0x10030` | PIO_STATUS | FPGA → ARM | Status do coprocessador (8 bits)

Protocolo de envio de cada instrução:
1. Lê o `pio_status`; se a FIFO está cheia, espera 100 µs e tenta de novo (até 2 s);
2. Escreve a palavra em `pio_cmd_data`;
3. Gera o pulso 0 → 1 → 0 em `pio_cmd_push`, com barreira `dsb` entre as escritas;
4. Fora do modo fila, espera a FIFO esvaziar e `busy = 0` (equivalente ao *done*).

Bits do `pio_status`: `[0]` busy, `[1]` modo fila, `[2]` FIFO cheia, `[3]` FIFO vazia, `[4]` VSYNC, `[5]` halt, `[6]` tilemap visível, `[7]` frame buffer visível.
<hr>
</details>

## Especificação do Hardware

<details>
<summary>Placa e ferramentas</summary>

Item | Especificação
:--- | :---
Placa | Terasic DE1-SoC — revisão *(preencher: impressa na placa)*
FPGA | Intel Cyclone V SoC 5CSEMA5F31C6
HPS | ARM Cortex-A9 dual-core
Sistema operacional do HPS | Linux embarcado — kernel *(preencher: `uname -r`)*
Compilador | `gcc` nativo da placa (C99, `-pthread`)
Ferramenta de síntese | Quartus Prime 25.1std.0 Lite Edition
Saída de vídeo | Conector VGA da placa (640 × 480 a 60 Hz; cena lógica de 320 × 240)
Entrada | Teclado USB e controles USB nas portas USB-A do HPS
Clocks do coprocessador | 25 MHz (pixel) e 100 MHz (sistema), a partir do `CLOCK_50`

### Síntese do coprocessador

Recurso | Uso | Disponível | %
:--- | ---: | ---: | :---:
ALMs | 5.351 | 32.070 | 17 %
Registradores | 8.639 | — | —
Bits de memória em bloco | 1.985.569 | 4.065.280 | 49 %
Blocos de RAM (M10K) | 250 | 397 | 63 %
Blocos DSP | 12 | 87 | 14 %
PLLs | 2 | 6 | 33 %
Pinos | 382 | 457 | 84 %

Fmax (modelo Slow 1100 mV 85 °C): `clk_sys` 116,86 MHz (alvo 100 MHz), `clk_pix` 49,73 MHz (alvo 25 MHz) e `CLOCK_50` 80,95 MHz.
<hr>
</details>

## Compilação e Execução

<details>
<summary>Instruções de reprodução</summary>

#### 1. Gravar o coprocessador na FPGA

No PC com a placa ligada ao USB-Blaster, pela pasta do projeto Quartus:

```bash
quartus_pgm -m jtag -o "p;output_files/soc_system.sof@2"
```

O `@2` indica a FPGA, o segundo dispositivo da cadeia JTAG da DE1-SoC (o primeiro é o HPS).

#### 2. Copiar o jogo para a placa

```bash
scp -r Jogo/ <usuario>@<ip-da-placa>:~/
ssh <usuario>@<ip-da-placa>
```

#### 3. Compilar e executar

```bash
cd ~/Jogo
make clean && make
sudo ./jogo
```

O `sudo` é necessário porque o jogo abre `/dev/mem` (driver) e `/dev/input/event*` (teclado e controles). Os teclados e controles devem estar nas **portas USB-A da placa**: o teclado do PC usado no SSH não controla o jogo.

Também é possível cross-compilar no PC com `make CROSS=arm-linux-gnueabihf-` e copiar o binário `jogo` para a placa.

#### Opções de execução

Comando | Para quê
:--- | :---
`sudo ./jogo` | Execução normal
`JOGO_USB_DEBUG=1 sudo -E ./jogo` | Mostra no terminal cada tecla e botão recebido
`JOGO_CONTROLE_PERFIL=xbox sudo -E ./jogo` | Força o perfil do controle (`posicional`, `xbox` ou `numerado`)

</details>
