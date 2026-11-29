#makefile: compila o jogo para a de1-soc (hps armv7)
#
#make: compila na própria placa (gcc arm)
#make CROSS=arm-linux-gnueabihf-: cross-compila no pc
#make test: testa a lógica no pc (sem placa)
#make test-telas: testa estados, menu, pause, intro, hud no pc
#make test-entrada: testa o teclado (v/shift chutam, sem q) no pc
#make bench: mede ups/fps/latência no pc (threads reais, vsync simulada)
#make clean: remove objetos e binário
#sudo ./jogo: executa (precisa de /dev/mem + /dev/input)
#
#threads (pthread): entrada do teclado, lógica do jogo e envio gráfico (main.c)
#desempenho (perf.c): ups/fps/latência no terminal e ups/fps no canto da tela
#teclado: usa a api nativa do linux (<linux/input.h> / /dev/input/event*)
#não precisa de libusb nem libinput, só acesso aos device nodes
#
#três camadas (cada uma só enxerga a de baixo):
#1) aplicação em c: game.c / level.c / screens.c / main.c (regras), input.c / input_usb.c
#(teclado usb via evdev), map.c / object.c (grade, sprites, colisão), desenham só pela api
#2) driver: coproc_driver.s (assembly, api em coproc_driver.h) monta e envia as instruções
#3) coprocessador gráfico no fpga (projeto quartus)
#o assembly é montado em separado e só se liga ao c no link

CROSS ?=
CC = $(CROSS)gcc
CFLAGS = -O2 -Wall -Wextra -std=c99 -pthread -MMD -MP
LDFLAGS =
LDLIBS = -pthread -lrt
C_SRCS = main.c game.c level.c screens.c map.c object.c input.c input_usb.c perf.c
S_SRCS = coproc_driver.s
OBJS = $(C_SRCS:.c=.o) $(S_SRCS:.s=.o)
TARGET = jogo

.PHONY: all clean run test test-telas test-entrada bench

all: $(TARGET)

#liga os objetos c e o assembly no executável
$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

#compila cada .c (gera também o .d com as dependências dos headers)
%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

#monta o driver em assembly
%.o: %.s
	$(CC) -c -o $@ $<

#roda a lógica no pc (sem placa): troca o driver .s por um falso
test:
	gcc -std=c99 -O2 -Wall -Wextra -pthread -I. -o teste_pc tests/test_logic.c tests/mock_driver.c \
	    game.c level.c screens.c map.c object.c perf.c
	./teste_pc

#testa o fluxo das telas (abertura -> menu -> partida -> fim) no pc
test-telas:
	gcc -std=c99 -O2 -Wall -Wextra -pthread -I. -o teste_telas tests/test_screens.c tests/mock_driver.c \
	    game.c level.c screens.c map.c object.c perf.c
	./teste_telas

#testa o mapeamento do teclado (q removido, v/shift chutam) e o perf.c
test-entrada:
	gcc -std=c99 -O2 -Wall -Wextra -pthread -I. -o teste_entrada tests/test_input.c input_usb.c perf.c -lrt
	./teste_entrada

#mede desempenho no pc com as 3 threads reais e vsync simulada (60 hz e 30 hz)
bench:
	gcc -std=c99 -O2 -Wall -Wextra -pthread -I. -o bench_perf tests/bench_perf.c \
	    game.c level.c screens.c map.c object.c perf.c input.c input_usb.c -lrt
	./bench_perf 60 10
	./bench_perf 30 10

#compila e executa na placa
run: $(TARGET)
	sudo ./$(TARGET)

clean:
	rm -f $(OBJS) $(OBJS:.o=.d) $(TARGET) teste_pc teste_telas teste_entrada bench_perf

-include $(OBJS:.o=.d)