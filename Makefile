CC = gcc
CFLAGS = -Wall -g -fopenmp -Iinclude
LIBS = -lglut -lGL -lGLU -lm -fopenmp

SRC = src/main.c src/member.c src/comm.c src/config.c src/graphics.c
OUT = build/project

all:
	$(CC) $(CFLAGS) $(SRC) -o $(OUT) $(LIBS)

run: all
	./$(OUT) config.txt

clean:
	rm -f $(OUT)