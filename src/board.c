#include "board.h"
#include <stdlib.h>
#include <assert.h>

static U64 pieceKeys[2][6][64];
static U64 sideKey;
static U64 epKeys[8];
static U64 castleKeys[16];
static bool hashInit = false;

static U64 splitmix64(U64* s) {
    U64 z = (*s += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

void board_hash_init(void) {
    if (hashInit) return;
    hashInit = true;
    U64 seed = 123456789;
    for (int c = 0; c < 2; c++)
        for (int t = 0; t < 6; t++)
            for (int s = 0; s < 64; s++)
                pieceKeys[c][t][s] = splitmix64(&seed);
    sideKey = splitmix64(&seed);
    for (int i = 0; i < 8; i++)
        epKeys[i] = splitmix64(&seed);
    for (int i = 0; i < 16; i++)
        castleKeys[i] = splitmix64(&seed);
}

U64 board_get_side_key(void) {
    board_hash_init();
    return sideKey;
}

static int castleMask(const Board* b) {
    int m = 0;
    if (!b->whiteKingMoved && !b->whiteRookKingsideMoved) m |= 1;
    if (!b->whiteKingMoved && !b->whiteRookQueensideMoved) m |= 2;
    if (!b->blackKingMoved && !b->blackRookKingsideMoved) m |= 4;
    if (!b->blackKingMoved && !b->blackRookQueensideMoved) m |= 8;
    return m;
}

void board_init(Board* b) {
    board_hash_init();
    b->historyCount = 0;
    board_reset(b);
}

void board_reset(Board* b) {
    for (int r = 0; r < BOARD_SIZE; ++r)
        for (int c = 0; c < BOARD_SIZE; ++c) {
            free(b->squares[r][c]);
            b->squares[r][c] = NULL;
        }

    for (int i = 0; i < b->historyCount; ++i)
        free(b->history[i].captured);
    b->historyCount = 0;
    b->hash = 0;

    static const Type backRank[8] = {ROOK, KNIGHT, BISHOP, QUEEN, KING, BISHOP, KNIGHT, ROOK};

    for (int c = 0; c < 8; c++) {
        Piece* p = malloc(sizeof(Piece));
        p->color = PIECE_BLACK; p->type = backRank[c];
        b->squares[0][c] = p;
        b->hash ^= pieceKeys[PIECE_BLACK][backRank[c]][c];
    }
    for (int c = 0; c < 8; c++) {
        Piece* p = malloc(sizeof(Piece));
        p->color = PIECE_BLACK; p->type = PAWN;
        b->squares[1][c] = p;
        b->hash ^= pieceKeys[PIECE_BLACK][PAWN][8 + c];
    }
    for (int c = 0; c < 8; c++) {
        Piece* p = malloc(sizeof(Piece));
        p->color = PIECE_WHITE; p->type = backRank[c];
        b->squares[7][c] = p;
        b->hash ^= pieceKeys[PIECE_WHITE][backRank[c]][56 + c];
    }
    for (int c = 0; c < 8; c++) {
        Piece* p = malloc(sizeof(Piece));
        p->color = PIECE_WHITE; p->type = PAWN;
        b->squares[6][c] = p;
        b->hash ^= pieceKeys[PIECE_WHITE][PAWN][48 + c];
    }

    b->whiteKingMoved = false;
    b->whiteRookKingsideMoved = false;
    b->whiteRookQueensideMoved = false;
    b->blackKingMoved = false;
    b->blackRookKingsideMoved = false;
    b->blackRookQueensideMoved = false;
    b->hasEnPassant = false;

    b->hash ^= castleKeys[0b1111];
}

void board_destroy(Board* b) {
    for (int r = 0; r < BOARD_SIZE; ++r)
        for (int c = 0; c < BOARD_SIZE; ++c)
            free(b->squares[r][c]);
    for (int i = 0; i < b->historyCount; ++i)
        free(b->history[i].captured);
}

Piece* board_at(const Board* b, int row, int col) {
    if (!board_is_in_bounds(row, col)) return NULL;
    return b->squares[row][col];
}

bool board_is_in_bounds(int row, int col) {
    return row >= 0 && row < BOARD_SIZE && col >= 0 && col < BOARD_SIZE;
}

bool board_is_empty(const Board* b, int row, int col) {
    return board_is_in_bounds(row, col) && b->squares[row][col] == NULL;
}

static bool isEnemy(const Piece* p, PieceColor us) {
    return p && p->color != us;
}
static bool isFriendly(const Piece* p, PieceColor us) {
    return p && p->color == us;
}

void board_find_king(const Board* b, PieceColor color, int* outRow, int* outCol) {
    for (int r = 0; r < BOARD_SIZE; ++r)
        for (int c = 0; c < BOARD_SIZE; ++c)
            if (b->squares[r][c] && b->squares[r][c]->color == color
                && b->squares[r][c]->type == KING) {
                *outRow = r;
                *outCol = c;
                return;
            }
    *outRow = -1;
    *outCol = -1;
}

// Square attacked detection
static bool isSquareAttacked(const Board* b, int row, int col, PieceColor byColor) {
    int dir = (byColor == PIECE_WHITE) ? 1 : -1;
    for (int dc = -1; dc <= 1; dc += 2) {
        int r = row + dir, c = col + dc;
        if (board_is_in_bounds(r, c) && b->squares[r][c]) {
            Piece* p = b->squares[r][c];
            if (p->color == byColor && p->type == PAWN)
                return true;
        }
    }

    const int knightOffsets[8][2] = {
        {2,1},{2,-1},{-2,1},{-2,-1},
        {1,2},{1,-2},{-1,2},{-1,-2}
    };
    for (int i = 0; i < 8; ++i) {
        int r = row + knightOffsets[i][0], c = col + knightOffsets[i][1];
        if (board_is_in_bounds(r, c) && b->squares[r][c]) {
            Piece* p = b->squares[r][c];
            if (p->color == byColor && p->type == KNIGHT)
                return true;
        }
    }

    for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
            if (dr == 0 && dc == 0) continue;
            int r = row + dr, c = col + dc;
            if (board_is_in_bounds(r, c) && b->squares[r][c]) {
                Piece* p = b->squares[r][c];
                if (p->color == byColor && p->type == KING)
                    return true;
            }
        }
    }

    const int straight[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    for (int i = 0; i < 4; ++i) {
        int r = row + straight[i][0], c = col + straight[i][1];
        while (board_is_in_bounds(r, c)) {
            if (b->squares[r][c]) {
                Piece* p = b->squares[r][c];
                if (p->color == byColor && (p->type == ROOK || p->type == QUEEN))
                    return true;
                break;
            }
            r += straight[i][0];
            c += straight[i][1];
        }
    }

    const int diag[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
    for (int i = 0; i < 4; ++i) {
        int r = row + diag[i][0], c = col + diag[i][1];
        while (board_is_in_bounds(r, c)) {
            if (b->squares[r][c]) {
                Piece* p = b->squares[r][c];
                if (p->color == byColor && (p->type == BISHOP || p->type == QUEEN))
                    return true;
                break;
            }
            r += diag[i][0];
            c += diag[i][1];
        }
    }

    return false;
}

// Check / Checkmate / Stalemate
bool board_is_in_check(const Board* b, PieceColor color) {
    int kr, kc;
    board_find_king(b, color, &kr, &kc);
    return isSquareAttacked(b, kr, kc, opponent(color));
}

bool board_is_checkmate(Board* b, PieceColor color) {
    if (!board_is_in_check(b, color)) return false;
    MoveList moves;
    for (int r = 0; r < BOARD_SIZE; ++r)
        for (int c = 0; c < BOARD_SIZE; ++c)
            if (b->squares[r][c] && b->squares[r][c]->color == color) {
                board_get_legal_moves(b, r, c, &moves);
                if (moves.count > 0) return false;
            }
    return true;
}

bool board_is_stalemate(Board* b, PieceColor color) {
    if (board_is_in_check(b, color)) return false;
    MoveList moves;
    for (int r = 0; r < BOARD_SIZE; ++r)
        for (int c = 0; c < BOARD_SIZE; ++c)
            if (b->squares[r][c] && b->squares[r][c]->color == color) {
                board_get_legal_moves(b, r, c, &moves);
                if (moves.count > 0) return false;
            }
    return true;
}

// Pseudo-legal move generation
static void addSlidingMoves(const Board* b, int row, int col, PieceColor color,
                            const int directions[][2], int numDirs, MoveList* moves) {
    for (int i = 0; i < numDirs; ++i) {
        int r = row + directions[i][0], c = col + directions[i][1];
        while (board_is_in_bounds(r, c)) {
            if (board_is_empty(b, r, c)) {
                moves->moves[moves->count][0] = r;
                moves->moves[moves->count][1] = c;
                moves->count++;
            } else if (isEnemy(b->squares[r][c], color)) {
                moves->moves[moves->count][0] = r;
                moves->moves[moves->count][1] = c;
                moves->count++;
                break;
            } else {
                break;
            }
            r += directions[i][0];
            c += directions[i][1];
        }
    }
}

static void addPawnMoves(const Board* b, int row, int col, PieceColor color,
                         MoveList* moves) {
    int dir = (color == PIECE_WHITE) ? -1 : 1;
    int startRow = (color == PIECE_WHITE) ? 6 : 1;

    int nr = row + dir;
    if (board_is_in_bounds(nr, col) && board_is_empty(b, nr, col)) {
        moves->moves[moves->count][0] = nr;
        moves->moves[moves->count][1] = col;
        moves->count++;
        int nr2 = row + 2 * dir;
        if (row == startRow && board_is_empty(b, nr2, col)) {
            moves->moves[moves->count][0] = nr2;
            moves->moves[moves->count][1] = col;
            moves->count++;
        }
    }

    for (int dc = -1; dc <= 1; dc += 2) {
        int nc = col + dc;
        if (board_is_in_bounds(nr, nc)) {
            if (b->squares[nr][nc] && isEnemy(b->squares[nr][nc], color)) {
                moves->moves[moves->count][0] = nr;
                moves->moves[moves->count][1] = nc;
                moves->count++;
            }
            if (b->hasEnPassant && nr == b->enPassantRow && nc == b->enPassantCol) {
                moves->moves[moves->count][0] = nr;
                moves->moves[moves->count][1] = nc;
                moves->count++;
            }
        }
    }
}

static void addKnightMoves(const Board* b, int row, int col, PieceColor color,
                           MoveList* moves) {
    const int offsets[8][2] = {
        {2,1},{2,-1},{-2,1},{-2,-1},
        {1,2},{1,-2},{-1,2},{-1,-2}
    };
    for (int i = 0; i < 8; ++i) {
        int r = row + offsets[i][0], c = col + offsets[i][1];
        if (board_is_in_bounds(r, c) && !isFriendly(b->squares[r][c], color)) {
            moves->moves[moves->count][0] = r;
            moves->moves[moves->count][1] = c;
            moves->count++;
        }
    }
}

static void addKingMoves(const Board* b, int row, int col, PieceColor color,
                         MoveList* moves) {
    for (int dr = -1; dr <= 1; ++dr)
        for (int dc = -1; dc <= 1; ++dc) {
            if (dr == 0 && dc == 0) continue;
            int r = row + dr, c = col + dc;
            if (board_is_in_bounds(r, c) && !isFriendly(b->squares[r][c], color)) {
                moves->moves[moves->count][0] = r;
                moves->moves[moves->count][1] = c;
                moves->count++;
            }
        }

    bool kingside, queenside;
    if (color == PIECE_WHITE) {
        kingside = !b->whiteKingMoved && !b->whiteRookKingsideMoved;
        queenside = !b->whiteKingMoved && !b->whiteRookQueensideMoved;
    } else {
        kingside = !b->blackKingMoved && !b->blackRookKingsideMoved;
        queenside = !b->blackKingMoved && !b->blackRookQueensideMoved;
    }

    int backRow = (color == PIECE_WHITE) ? 7 : 0;

    if (kingside && board_is_empty(b, backRow, 5) && board_is_empty(b, backRow, 6)) {
        if (!isSquareAttacked(b, backRow, 4, opponent(color)) &&
            !isSquareAttacked(b, backRow, 5, opponent(color)) &&
            !isSquareAttacked(b, backRow, 6, opponent(color))) {
            moves->moves[moves->count][0] = backRow;
            moves->moves[moves->count][1] = 6;
            moves->count++;
        }
    }

    if (queenside && board_is_empty(b, backRow, 3)
        && board_is_empty(b, backRow, 2) && board_is_empty(b, backRow, 1)) {
        if (!isSquareAttacked(b, backRow, 4, opponent(color)) &&
            !isSquareAttacked(b, backRow, 3, opponent(color)) &&
            !isSquareAttacked(b, backRow, 2, opponent(color))) {
            moves->moves[moves->count][0] = backRow;
            moves->moves[moves->count][1] = 2;
            moves->count++;
        }
    }
}

static void generatePseudoMoves(const Board* b, int row, int col, MoveList* moves) {
    moves->count = 0;
    Piece* piece = b->squares[row][col];
    if (!piece) return;

    const int bishopDirs[4][2] = {{1,1},{1,-1},{-1,1},{-1,-1}};
    const int rookDirs[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    const int queenDirs[8][2] = {
        {1,0},{-1,0},{0,1},{0,-1},
        {1,1},{1,-1},{-1,1},{-1,-1}
    };

    switch (piece->type) {
        case PAWN:   addPawnMoves(b, row, col, piece->color, moves); break;
        case KNIGHT: addKnightMoves(b, row, col, piece->color, moves); break;
        case BISHOP: addSlidingMoves(b, row, col, piece->color, bishopDirs, 4, moves); break;
        case ROOK:   addSlidingMoves(b, row, col, piece->color, rookDirs, 4, moves); break;
        case QUEEN:  addSlidingMoves(b, row, col, piece->color, queenDirs, 8, moves); break;
        case KING:   addKingMoves(b, row, col, piece->color, moves); break;
    }
}

void board_make_move(Board* b, int fromRow, int fromCol, int toRow, int toCol, Type promoType) {
    assert(b->historyCount < MAX_HISTORY);
    SavedState* s = &b->history[b->historyCount++];

    s->fromRow = fromRow;
    s->fromCol = fromCol;
    s->toRow = toRow;
    s->toCol = toCol;
    s->whiteKingMoved = b->whiteKingMoved;
    s->whiteRookKingsideMoved = b->whiteRookKingsideMoved;
    s->whiteRookQueensideMoved = b->whiteRookQueensideMoved;
    s->blackKingMoved = b->blackKingMoved;
    s->blackRookKingsideMoved = b->blackRookKingsideMoved;
    s->blackRookQueensideMoved = b->blackRookQueensideMoved;
    s->hasEnPassant = b->hasEnPassant;
    s->enPassantRow = b->enPassantRow;
    s->enPassantCol = b->enPassantCol;
    s->captured = NULL;
    s->wasEnPassant = false;
    s->promoted = false;
    s->promoType = 0;
    s->hash = b->hash;

    Piece* moving = b->squares[fromRow][fromCol];
    assert(moving);

    if (b->hasEnPassant)
        b->hash ^= epKeys[b->enPassantCol];

    int oldCastle = castleMask(b);
    b->hash ^= castleKeys[oldCastle];
 
    b->hash ^= pieceKeys[moving->color][moving->type][fromRow * 8 + fromCol];

    // En passant capture
    if (moving->type == PAWN && b->hasEnPassant
        && toRow == b->enPassantRow && toCol == b->enPassantCol) {
        s->captured = b->squares[fromRow][toCol];
        b->squares[fromRow][toCol] = NULL;
        s->wasEnPassant = true;
        b->hash ^= pieceKeys[opponent(moving->color)][PAWN][fromRow * 8 + toCol];
    }

    // Normal capture
    if (!s->captured) {
        s->captured = b->squares[toRow][toCol];
        if (s->captured) {
            b->squares[toRow][toCol] = NULL;
            b->hash ^= pieceKeys[s->captured->color][s->captured->type][toRow * 8 + toCol];
        }
    }

    // Move piece
    b->squares[toRow][toCol] = b->squares[fromRow][fromCol];
    b->squares[fromRow][fromCol] = NULL;

    Piece* moved = b->squares[toRow][toCol];

    // Promotion
    if (moved->type == PAWN && (toRow == 0 || toRow == 7)) {
        Type pt = promoType ? promoType : QUEEN;
        moved->type = pt;
        s->promoted = true;
        s->promoType = pt;
    }
 
    b->hash ^= pieceKeys[moved->color][moved->type][toRow * 8 + toCol];

    b->hasEnPassant = false;
    if (moved->type == PAWN && abs(toRow - fromRow) == 2) {
        b->hasEnPassant = true;
        b->enPassantRow = (fromRow + toRow) / 2;
        b->enPassantCol = fromCol;
        b->hash ^= epKeys[b->enPassantCol];
    }

    // Castling rook move
    if (moved->type == KING) {
        if (moved->color == PIECE_WHITE) b->whiteKingMoved = true;
        else b->blackKingMoved = true;

        if (toCol - fromCol == 2) {
            b->squares[fromRow][5] = b->squares[fromRow][7];
            b->squares[fromRow][7] = NULL;
            b->hash ^= pieceKeys[moved->color][ROOK][fromRow * 8 + 7];
            b->hash ^= pieceKeys[moved->color][ROOK][fromRow * 8 + 5];
        }
        if (toCol - fromCol == -2) {
            b->squares[fromRow][3] = b->squares[fromRow][0];
            b->squares[fromRow][0] = NULL;
            b->hash ^= pieceKeys[moved->color][ROOK][fromRow * 8 + 0];
            b->hash ^= pieceKeys[moved->color][ROOK][fromRow * 8 + 3];
        }
    }

    if (moved->type == ROOK) {
        if (fromRow == 7 && fromCol == 0) b->whiteRookQueensideMoved = true;
        if (fromRow == 7 && fromCol == 7) b->whiteRookKingsideMoved = true;
        if (fromRow == 0 && fromCol == 0) b->blackRookQueensideMoved = true;
        if (fromRow == 0 && fromCol == 7) b->blackRookKingsideMoved = true;
    }

    if (toRow == 7 && toCol == 0) b->whiteRookQueensideMoved = true;
    if (toRow == 7 && toCol == 7) b->whiteRookKingsideMoved = true;
    if (toRow == 0 && toCol == 0) b->blackRookQueensideMoved = true;
    if (toRow == 0 && toCol == 7) b->blackRookKingsideMoved = true;
 
    int newCastle = castleMask(b);
    b->hash ^= castleKeys[newCastle];
}

void board_undo_move(Board* b) {
    if (b->historyCount == 0) return;
    SavedState* s = &b->history[--b->historyCount];

    b->hash = s->hash;

    b->whiteKingMoved = s->whiteKingMoved;
    b->whiteRookKingsideMoved = s->whiteRookKingsideMoved;
    b->whiteRookQueensideMoved = s->whiteRookQueensideMoved;
    b->blackKingMoved = s->blackKingMoved;
    b->blackRookKingsideMoved = s->blackRookKingsideMoved;
    b->blackRookQueensideMoved = s->blackRookQueensideMoved;
    b->hasEnPassant = s->hasEnPassant;
    b->enPassantRow = s->enPassantRow;
    b->enPassantCol = s->enPassantCol;

    Piece* moved = b->squares[s->toRow][s->toCol];
    if (moved && moved->type == KING && abs(s->toCol - s->fromCol) == 2) {
        if (s->toCol - s->fromCol == 2) {
            b->squares[s->fromRow][7] = b->squares[s->fromRow][5];
            b->squares[s->fromRow][5] = NULL;
        } else {
            b->squares[s->fromRow][0] = b->squares[s->fromRow][3];
            b->squares[s->fromRow][3] = NULL;
        }
    }

    if (s->promoted && moved) {
        moved->type = PAWN;
    }

    b->squares[s->fromRow][s->fromCol] = b->squares[s->toRow][s->toCol];
    b->squares[s->toRow][s->toCol] = NULL;

    if (s->wasEnPassant) {
        b->squares[s->fromRow][s->toCol] = s->captured;
    } else {
        b->squares[s->toRow][s->toCol] = s->captured;
    }
    s->captured = NULL;
}

void board_get_legal_moves(Board* b, int row, int col, MoveList* out) {
    out->count = 0;
    Piece* piece = b->squares[row][col];
    if (!piece) return;

    PieceColor us = piece->color;
    MoveList pseudo;
    generatePseudoMoves(b, row, col, &pseudo);

    for (int i = 0; i < pseudo.count; ++i) {
        int tr = pseudo.moves[i][0];
        int tc = pseudo.moves[i][1];
        board_make_move(b, row, col, tr, tc, 0);
        if (!board_is_in_check(b, us)) {
            out->moves[out->count][0] = tr;
            out->moves[out->count][1] = tc;
            out->count++;
        }
        board_undo_move(b);
    }
}

void board_copy(Board* dst, const Board* src) {
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++) {
            if (src->squares[r][c]) {
                Piece* p = malloc(sizeof(Piece));
                *p = *src->squares[r][c];
                dst->squares[r][c] = p;
            } else dst->squares[r][c] = NULL;
        }
    dst->whiteKingMoved = src->whiteKingMoved;
    dst->whiteRookKingsideMoved = src->whiteRookKingsideMoved;
    dst->whiteRookQueensideMoved = src->whiteRookQueensideMoved;
    dst->blackKingMoved = src->blackKingMoved;
    dst->blackRookKingsideMoved = src->blackRookKingsideMoved;
    dst->blackRookQueensideMoved = src->blackRookQueensideMoved;
    dst->enPassantRow = src->enPassantRow;
    dst->enPassantCol = src->enPassantCol;
    dst->hasEnPassant = src->hasEnPassant;
    dst->historyCount = 0;
    dst->hash = src->hash;
}

void board_clear(Board* b) {
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++) {
            free(b->squares[r][c]);
            b->squares[r][c] = NULL;
        }
    b->hash = 0;
}
