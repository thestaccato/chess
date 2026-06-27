CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -O2 -I src -pthread
LDFLAGS = $(shell pkg-config --libs raylib)
CFLAGS += $(shell pkg-config --cflags raylib)

SRC = src/main.c src/board.c src/gui.c src/game.c src/engine.c src/book.c
OBJ = $(SRC:.c=.o)
TARGET = chess

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) -o $@ $^ $(LDFLAGS)

clean:
	rm -f $(OBJ) $(TARGET)

.PHONY: all clean
