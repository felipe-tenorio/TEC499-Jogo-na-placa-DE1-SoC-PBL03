<h1 align="center">
 TEC499-Jogo-na-placa-DE1-SoC-PBL03
</h1>
<h3 align="center">Bom Bavi — Jogo em C no Coprocessador FPGA</h3>
</div>

<div align="center">
 <figure>
  <img src="Docs/tela_inicial.png" width="600px"/>
  <figcaption>
    <p align="center">
     <b>Figura 1</b> - Tela inicial do jogo
    </p>
  </figcaption>
 </figure>
</div>

## Descrição do Projeto
<details>
  <summary>Descrição</summary>

  Esse repositório mostra o resultado da última etapa de implementação de um jogo na placa **DE1-SoC**. Na primeira etapa foi desenvolvido o núcleo gráfico em FPGA (background, sprites e polígonos no VGA). Na segunda, esse núcleo virou um **coprocessador gráfico programável**, com ISA própria de 32 bits, e foi criado o driver em **Assembly ARM** que envia as instruções pelo barramento MMIO.

  Nesta terceira etapa foi entregue o produto final: o jogo **BomBavi**, com toda a lógica escrita na **linguagem C** e executado no processador ARM (HPS) da placa sob Linux. É um jogo de arena no estilo Bomberman para dois jogadores, **BA (Bahia)** contra **VI (Vitória)**. A aplicação implementa a lógica do jogo como máquina de estados, lê o teclado e os controles USB conectados à placa e monta a cena **somente pela API do driver**. A CPU não desenha nenhum pixel: toda a imagem é gerada pelo coprocessador a partir dos comandos da ISA.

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
 <summary><h2>Descrição dos autores e disciplina</h2></summary>
 Projeto solicitado pela área de Eletrônica do Departamento de Tecnologia do curso de Engenharia de Computação da UEFS e desenvolvido na disciplina MI-Sistemas Digitais (TEC499). A execução contou com o auxílio do professor e tutor Wild Freitas da Silva Santos e foi realizada por Antônio Fábio Bispo Lima Júnior, Felipe Tenório e João Marcus Ribeiro da Silva, tornando o resultado final possível.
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
     <b>Figura 4</b> - Diagrama de estados do jogo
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

<div align="center">
 <figure>
  <img src="Docs/parede.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 5</b> - Tempo do jogo acaba e a última parede fecha 
    </p>
  </figcaption>
 </figure>
</div>

- **Arena:** grade lógica de 20 × 15 células de 16 × 16 px (no hardware, 40 × 30 tiles de 8 × 8), com o HUD nas linhas de cima (vidas, relógio e placar);
- **Jogadores:** 3 vidas, hitbox de 12 × 12 dentro do sprite de 16 × 16, passo de 4 px e "ajuda de quina" de 6 px para entrar nos corredores;
- **Bombas:** 1 por jogador, pavio de 90 quadros (~3 s), explosão em cruz com alcance 1 (alcance 2 com o item de fogo) e **reação em cadeia** ao atingir outra bomba;
- **Blocos e itens:** cerca de 60 % das células candidatas viram blocos destrutíveis a cada rodada. Sob os blocos podem estar: fogo extra (8 %), vida extra (4 %) e chute (10 %);
- **Chute:** com o item, a bomba voa em arco por 12 quadros na direção do adversário;
- **Dificuldade:** a rodada dura 03:00 e, a cada 30 s, o mapa **encolhe um anel** de paredes (até 5). Quem estiver no anel perde uma vida. O HUD pisca 3 s antes de cada encolhimento e nos últimos 10 s;
- **Fim:** quando um jogador chega a 0 vidas ou o tempo zera. Vence quem tiver mais vidas; o placar BA × VI é mantido entre as partidas.

<div align="center">
 <figure>
  <img src="Docs/cura.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 6</b> - Jogador pegando item de cura para recuperar a vida
    </p>
  </figcaption>
 </figure>
</div>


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
     <b>Figura 7</b> - Mapeamento do controle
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

<div align="center">
 <figure>
  <img src="Docs/controles.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 8</b> - Jogo com dois controles como entradas
    </p>
  </figcaption>
 </figure>
</div>

#### Detecção e perfis de botões

Ao abrir cada `/dev/input/event*`, o jogo pergunta ao kernel o que o dispositivo sabe fazer. Se tem botões de gamepad (códigos 0x120 a 0x13e), é um controle; se tem as letras ou as setas, é um teclado. O resto (mouse, touchpad e sensores de movimento do DS4) é ignorado.

Cada driver do kernel numera os botões de um jeito. Por isso, ao abrir um controle, `setup_pad()` escolhe um **perfil** pelo fabricante e pelos botões que o dispositivo informa:

Perfil | Quando é escolhido | Bomba | Chute | Pausa
:--- | :--- | :---: | :---: | :---:
Posicional | Sony com o driver `hid-sony` / `hid-playstation` (DS4, DualSense) | `BTN_WEST` | `BTN_EAST` | `BTN_NORTH`
Xbox | Demais controles: driver `xpad` (Xbox, GameSir em X-input) e modo Android | `BTN_X` (0x133) | `BTN_B` (0x131) | `BTN_Y` (0x134)
Numerado | Sony com `hid-generic` (kernel antigo) e joysticks HID genéricos | botão 1 | botão 3 | botão 4

O perfil Xbox existe porque o driver `xpad` usa o **nome da letra** e não a posição: ele envia `BTN_X` (o mesmo número de `BTN_NORTH`) para o X, que fica à esquerda. Sem esse perfil, a bomba e a pausa ficariam trocadas na GameSir. Se a detecção errar em algum controle, a variável `JOGO_CONTROLE_PERFIL` força o perfil.

As setas também chegam de formas diferentes conforme o controle, e as três são tratadas: eixo `ABS_HAT0X/Y` (a maioria, incluindo o DS4), botões `BTN_DPAD_*` ou `BTN_TRIGGER_HAPPY1..4` (alguns controles com `xpad`). O analógico não é utilizado.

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

Resumo impresso ao sair:

<div align="center">
 <figure>
  <img src="Docs/terminal_desempenho.jpeg" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 9</b> - Desempenho no terminal
    </p>
  </figcaption>
 </figure>
</div>

### Resultados

A analise detalhada dos resultados de desempenho está no arquivo _Relatorio_Desempenho_PBL03_BomBavi.pdf_ localizado na pasta: _Arquivos_complementares_e_documentacao\Relatorio_de_desempenho_.

**Algumas pontuações:**

**Por que o pior caso fica abaixo de 100 ms:** a tecla é lida quase na hora (poll de 10 ms acordado pelo evento), espera no máximo um quadro de lógica (33,3 ms) e no máximo uma VSYNC (16,7 ms a 60 Hz). Somando, o pior caso fica em torno de 67 ms.

**Por que 30 FPS se o monitor roda a 60 Hz:** a thread gráfica só desenha quando a lógica produz um quadro novo. Como a lógica roda a 30 Hz, a tela recebe 30 imagens novas por segundo; redesenhar o mesmo estado não traria ganho.

**Uso de CPU:** o valor é do sistema inteiro, não só do jogo. Por isso varia conforme o que mais estiver rodando no Linux da placa. As threads passam a maior parte do tempo dormindo (`poll`, `clock_nanosleep` e espera da VSYNC).

### Gargalos identificados

- **Envio instrução a instrução pelo PIO:** cada instrução exige 3 acessos MMIO (dado, push = 1, push = 0) e a consulta ao status; o desenho *dirty* foi a forma de manter a quantidade de instruções baixa;
- **FIFO de 32 posições:** limita quantos tiles e sprites podem mudar em um único quadro sem espera;
- **Espera da VSYNC no `SWAP_FB`:** bloqueia a thread gráfica por até ~33 ms, o que exigiu separar a lógica em outra thread.

### Limitações

- Mouse USB não implementado (decisão de projeto);
- A API do driver carrega o tilemap, mas os padrões de tiles, os sprites e a paleta vêm dos `.mif` gravados na síntese;
- Os polígonos estão disponíveis na API, mas não são utilizados no jogo;
- Controles genéricos baratos (modo DirectInput) podem ter a ordem dos botões diferente e precisar de ajuste.

### Melhorias possíveis

- Substituir os PIOs por uma interface Avalon-MM com escrita direta na FIFO, ou por DMA, removendo o gargalo de envio;
- Gerar uma interrupção para o ARM no fim de cada quadro, evitando a consulta contínua ao status.

</details>
</details>

## Estrutura Implementada

<details>
<summary>Organização do código</summary>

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
`level.c` | Converte a fase escrita em texto na grade do mapa
`screens.c` | Telas de abertura, menu e fim, desenhadas com tiles, e efeitos (fogos, confete, troféu)
`map.c` | Mapa em grade, colisão por camadas, desenho *dirty* dos tiles e texto do HUD
`object.c` | Objetos com hitbox, movimento pixel a pixel com "ajuda de quina" e envio só dos sprites da tela que sofreram alteração 
`input.c` | Entrega à lógica a struct `Input` de cada quadro
`input_usb.c` | Leitura de teclados e controles por evdev, mapeamento dos botões e distribuição dos jogadores
`perf.c` | Medição de UPS, FPS, latências e CPU; resumo no terminal ao sair do jogo
`coproc_driver.s` | Driver em Assembly: `mmap` da ponte, validação dos parâmetros, montagem da palavra e protocolo de envio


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

- Segurar uma direção anda um passo a cada 2 quadros; com duas direções seguradas vale a última;
- Bomba, chute e pausa valem só no instante do aperto;
- Com um jogador no controle, as teclas dele no teclado são ignoradas (as setas); a tecla **P** sempre pausa;
- Para sair: opção **SAIR** no menu ou **Ctrl+C** no terminal.

<div align="center">
 <figure>
  <img src="Docs/chute.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 10</b> - Jogador chutando a bomba
    </p>
  </figcaption>
 </figure>
</div>

</details>

## API do Driver

<details>
<summary>Convenções e flags</summary>

O driver (`coproc_driver.s`) expõe **29 funções** declaradas em `coproc_driver.h`. Todas seguem a convenção **AAPCS** do ARM: os quatro primeiros argumentos vão em `r0`–`r3`, os demais na pilha, o retorno volta em `r0`, e `r4`–`r11` são preservados. Isso permite que o C chame o Assembly diretamente.

Restrições de uso:
- `coproc_init()` deve ser chamada primeiro e exige `sudo` (acesso a `/dev/mem`);
- a API deve ser usada por uma única thread (no jogo, a thread gráfica), não pode ser usada por duas ao mesmo tempo;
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
Placa | Terasic DE1-SoC
FPGA | Intel Cyclone V SoC 5CSEMA5F31C6
HPS | ARM Cortex-A9 dual-core
Sistema operacional do HPS | Linux embarcado
Compilador | `gcc` nativo da placa (C99, `-pthread`)
Ferramenta de síntese | Quartus Prime 25.1std.0 Lite Edition
Saída de vídeo | Conector VGA da placa (640 × 480 a 60 Hz; cena lógica de 320 × 240)
Entrada | Teclado USB e controles USB nas portas do HPS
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

No PC com a placa ligada ao USB-Blaster, pela pasta do projeto Quartus.


#### 2. Copiar o jogo para a placa

#### 3. Compilar e executar

```bash
cd ~/Jogo_Bombavi
make clean && make
sudo ./jogo
```

Instruções completas e detalhadas estão presentes no arquivo _Instrucoes_Reproducao_PBL03_BomBavi.pdf_ localizado na pasta: _Arquivos_complementares_e_documentacao\Instrucoes_de_reproducao_.

</details>

## Testes

<details>
<summary>Testes</summary>

#### Scripts de automação (no PC, sem a placa)
<details>
<summary>Suítes automáticas e benchmark</summary>

Os testes rodam no PC trocando o driver em Assembly por um driver falso (`tests/mock_driver.c`), que registra as chamadas e confere as faixas dos parâmetros. Assim a lógica pode ser validada sem a placa.

Comando | Arquivo | O que cobre | Verificações
:--- | :--- | :--- | :---:
`make test` | `tests/test_logic.c` | Partida: desenho inicial, movimento e animação, bombas, explosões, itens, vidas, encolhimento, chute e sorteio dos itens | 54
`make test-telas` | `tests/test_screens.c` | Abertura → menu → intro → partida, pausa (CONTINUAR, P e SAIR), os três fins, reinício pelo menu e SAIR | 35
`make test-entrada` | `tests/test_input.c` | Mapeamento do teclado, teclas não usadas e medição de latência pelo `perf` | 6
`gcc ... tests/test_controle.c` ¹ | `tests/test_controle.c` | Controles: DS4 (kernel novo e antigo), GameSir (X-input e Android), genéricos, menus, distribuição dos jogadores e aviso de falta de teclado | 42
`make bench` | `tests/bench_perf.c` | Três threads reais, VSYNC simulada a 60 e 30 Hz e robô de teclas | UPS, FPS, latência e CPU


**Resultado:** as 137 verificações passam e o benchmark atende aos dois requisitos de tempo. Os testes também conferem que **nenhum parâmetro inválido é enviado ao driver** durante uma partida.

</details>
<hr>

#### Cenários de teste na placa
<details>
<summary>Roteiro da demonstração em hardware</summary>

#### Cenário 1 - Inicialização do sistema
<details>
<summary>Boot, driver e coprocessador</summary>

**Procedimento:**
1. Gravar o `.sof` na FPGA e ligar o Linux da placa;
2. Executar `sudo ./jogo`.

**Saída esperada:**
- `coproc_init()` mapeia a ponte, confere o `.sof` e faz o reset total;
- o terminal mostra `Teclado aberto` / `Controle aberto` e o modo atual de entrada;
- a tela de abertura aparece no VGA.

<div align="center">
 <figure>
  <img src="Docs/tela_menu_inicial.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 11</b> - Tela inicial e menu
    </p>
  </figcaption>
 </figure>
</div>


</details>

#### Cenário 2 - Partida completa
<details>
<summary>Placar, explosões e destruição de blocos</summary>

**Procedimento:**
1. No menu, escolher JOGAR;
2. Plantar bombas, destruir blocos, pegar itens e provocar uma reação em cadeia;
3. Jogar até um jogador chegar a 0 vidas.

**Saída esperada:**
- a intro de 75 quadros e o relógio a partir de 03:00;
- a explosão em cruz destrói os blocos e revela itens;
- o mapa encolhe a cada 30 s;
- a tela de fim mostra o troféu e o placar BA × VI atualizado.

<div align="center">
 <figure>
  <img src="Docs/inicio_partida.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 12</b> - Inicio da partido do jogo
    </p>
  </figcaption>
 </figure>
</div>

</details>

#### Cenário 3 - Pausa, reinício e fim de jogo
<details>
<summary>Transições da máquina de estados</summary>

**Procedimento:**
1. Durante a partida, apertar P (ou triângulo): o painel CONTINUAR / SAIR aparece e a tela congela;
2. CONTINUAR (ou P de novo) volta ao jogo;
3. Pausar outra vez e escolher SAIR: volta ao menu com o placar zerado;
4. JOGAR de novo (reinício) e terminar a partida por tempo esgotado e por empate.

<div align="center">
 <figure>
  <img src="Docs/pausa_partida.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 13</b> - Partida pausada
    </p>
  </figcaption>
 </figure>
</div>

**Saída esperada:**
- o tempo e os jogadores ficam parados durante a pausa;
- cada fim (BA, VI ou empate) mostra a tela correta, e a confirmação volta ao menu.

<div align="center">
 <figure>
  <img src="Docs/fim_ba.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 14</b> - Fim com Bahia vencendo
    </p>
  </figcaption>
 </figure>
</div>

<div align="center">
 <figure>
  <img src="Docs/fim_vi.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 15</b> - Fim com Vitória vencendo
    </p>
  </figcaption>
 </figure>
</div>

<div align="center">
 <figure>
  <img src="Docs/fim_empate.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 16</b> - Fim com empate
    </p>
  </figcaption>
 </figure>
</div>


</details>

#### Cenário 4 - Entradas simultâneas e comandos inválidos
<details>
<summary>Dois jogadores ao mesmo tempo e entradas não mapeadas</summary>

**Procedimento:**
1. Os dois jogadores andam e plantam bombas ao mesmo tempo (teclado + teclado, teclado + controle e controle + controle);
2. Segurar duas direções ao mesmo tempo;
3. Apertar teclas e botões sem função (Q, Z, X do controle, L1/R1);
4. Ligar e desligar um controle com o jogo rodando;
5. Deixar só 1 controle conectado, sem teclado.

**Saída esperada:**
- os dois jogadores respondem de forma independente;
- com duas direções vale a última apertada (sem diagonal);
- teclas e botões sem função são ignorados;
- ao desligar o controle do VI, o outro controle passa a ser dele e o BA volta ao teclado;
- com 1 controle e sem teclado, o terminal pede um teclado ou outro controle;
- no driver, parâmetros fora da faixa retornam `-6` sem enviar nada (coberto pelos testes automáticos).


</details>

#### Cenário 5 - Medição de latência e taxa de atualização
<details>
<summary>Resumo do perf.c</summary>

**Procedimento:**
1. Jogar uma partida apertando teclas e botões;
2. Sair pelo menu (SAIR) ou com Ctrl+C.

**Saída esperada:**
- durante o jogo, uma linha `[perf]` por segundo com UPS, FPS, CPU e latências;
- ao sair, o resumo com a pior janela de lógica ≥ 30 Hz, a latência entrada → tela ≤ 100 ms e as duas linhas `Requisito ... : OK`.

<div align="center">
 <figure>
  <img src="Docs/medidor.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 17</b> - Medição em tempo real
    </p>
  </figcaption>
 </figure>
</div>


</details>

</details>

</details>

## Funcionalidades não atendidas

<details>
<summary>Itens não atendidos ou atendidos de forma parcial</summary>

Item do enunciado | Situação | Observação
:--- | :---: | :---
Leitura do **mouse USB** | Não atendido | A entrada é feita pelo teclado e, como extra, por até dois controles USB. O mouse pode ser lido pelo mesmo caminho do evdev (`EV_REL` / `BTN_LEFT`), mas não foi implementado (decisão de projeto).
Carregamento de **paleta e padrões** pela API do driver | Parcial | A API carrega o tilemap (`coproc_bg_carrega`) e escreve tiles; os padrões de tiles e sprites e a paleta vêm dos `.mif` gravados na síntese (há instruções na ISA destinadas à esta tarefa, porém foi escolhido não utilizá-las para não afetar tanto o desempenho do jogo).
Polígonos na cena do jogo | Não usado | As funções existem e foram testadas, mas a partida usa apenas tiles e sprites.
"Eliminação de agrupamentos" e pontuação | Adaptado | Em um jogo no estilo Bomberman, a eliminação é a destruição dos blocos pelas explosões (com reação em cadeia) e a pontuação é o placar de vitórias BA × VI, com vidas e relógio no HUD.

</details>

## Conclusão
<details>
 <summary>Resultados</summary>

O projeto desenvolveu um jogo completo em C usa um driver em Assembly ARM, que comanda um coprocessador gráfico feito para o jogo na FPGA. Cada camada tem uma responsabilidade clara e só conversa com a de baixo. Toda a imagem é gerada pelo coprocessador a partir das 29 funções da API, sem nenhum pixel desenhado pela CPU e sem bibliotecas de terceiros.

A lógica foi modelada como máquina de estados (abertura, menu, partida, pausa e fim) e roda em três threads sincronizadas. O relógio absoluto, a espera da VSYNC fora do mutex e o envio apenas do que mudou mantêm a lógica em 30 Hz estáveis e a resposta às entradas bem abaixo dos 100 ms exigidos. A entrada foi além do teclado: até dois controles USB podem ser usados, com mapeamento genérico por posição dos botões. Não foi necessário implementar o mouse USB.

</details>

<div align="center">
 <figure>
  <img src="Docs/morte_em_conjunto.gif" width="550px"/>
  <figcaption>
    <p align="center">
     <b>Figura 18</b> - Ambos os jogadores morrem ao mesmo tempo para a bomba
    </p>
  </figcaption>
 </figure>
</div>

</div>
