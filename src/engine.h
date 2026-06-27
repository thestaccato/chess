#ifndef ENGINE_H
#define ENGINE_H

#include "board.h"

void engine_init(void);
void engine_best_move(Board* board, PieceColor color,
                      int* outFromRow, int* outFromCol,
                      int* outToRow, int* outToCol,
                      int* outPromoType);
void engine_cancel(void);

#endif
