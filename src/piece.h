#ifndef PIECE_H
#define PIECE_H

typedef enum { PIECE_WHITE, PIECE_BLACK } PieceColor;
typedef enum { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING } Type;

typedef struct {
    PieceColor color;
    Type type;
} Piece;

static inline PieceColor opponent(PieceColor c) {
    return c == PIECE_WHITE ? PIECE_BLACK : PIECE_WHITE;
}

#endif
