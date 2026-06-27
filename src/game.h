#ifndef GAME_H
#define GAME_H

#include "board.h"

typedef struct {
    Board board;
    PieceColor currentPlayer;
    int moveCount;
} Game;

void game_init(Game* g);
void game_run(Game* g);

#endif
