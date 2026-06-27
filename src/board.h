#ifndef BOARD_H
#define BOARD_H

#include "piece.h"
#include <stdbool.h>
#include <stdint.h>

#define BOARD_SIZE 8
#define MAX_MOVES 64
#define MAX_HISTORY 2048

typedef uint64_t U64;

typedef struct {
    int moves[MAX_MOVES][2];
    int count;
} MoveList;

typedef struct {
    int fromRow, fromCol, toRow, toCol;
    bool whiteKingMoved;
    bool whiteRookKingsideMoved;
    bool whiteRookQueensideMoved;
    bool blackKingMoved;
    bool blackRookKingsideMoved;
    bool blackRookQueensideMoved;
    bool hasEnPassant;
    int enPassantRow, enPassantCol;
    Piece* captured;
    bool wasEnPassant;
    bool promoted;
    Type promoType;
    U64 hash;
} SavedState;

typedef struct {
    Piece* squares[BOARD_SIZE][BOARD_SIZE];
    bool whiteKingMoved;
    bool whiteRookKingsideMoved;
    bool whiteRookQueensideMoved;
    bool blackKingMoved;
    bool blackRookKingsideMoved;
    bool blackRookQueensideMoved;
    int enPassantRow;
    int enPassantCol;
    bool hasEnPassant;
    SavedState history[MAX_HISTORY];
    int historyCount;
    U64 hash;
} Board;

void board_init(Board* b);
void board_reset(Board* b);
void board_destroy(Board* b);
Piece* board_at(const Board* b, int row, int col);
bool board_is_in_bounds(int row, int col);
bool board_is_empty(const Board* b, int row, int col);
void board_get_legal_moves(Board* b, int row, int col, MoveList* out);
bool board_is_in_check(const Board* b, PieceColor color);
bool board_is_checkmate(Board* b, PieceColor color);
bool board_is_stalemate(Board* b, PieceColor color);
void board_make_move(Board* b, int fromRow, int fromCol, int toRow, int toCol, Type promoType);
void board_undo_move(Board* b);
void board_find_king(const Board* b, PieceColor color, int* outRow, int* outCol);
void board_copy(Board* dst, const Board* src);
void board_clear(Board* b);
void board_hash_init(void);
U64 board_get_side_key(void);

#endif
