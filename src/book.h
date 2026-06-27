#ifndef BOOK_H
#define BOOK_H

#include "board.h"

void book_init(void);
bool book_probe(const Board* board, PieceColor color,
                int* outFromRow, int* outFromCol,
                int* outToRow, int* outToCol);

#endif
