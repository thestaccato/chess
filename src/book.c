#include "book.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

// ---------------------------------------------------------------------------
// Book entry
// ---------------------------------------------------------------------------
typedef struct {
    U64 hash;
    int fr, fc, tr, tc;
} BookEntry;

static BookEntry book[256];
static int bookCount;

// ---------------------------------------------------------------------------
// UCI move parsing
// ---------------------------------------------------------------------------
static bool parseUCI(const char* s, int* fr, int* fc, int* tr, int* tc) {
    if (!s || strlen(s) < 4) return false;
    *fc = s[0] - 'a';
    *fr = '8' - s[1];
    *tc = s[2] - 'a';
    *tr = '8' - s[3];
    return board_is_in_bounds(*fr, *fc) && board_is_in_bounds(*tr, *tc);
}

// ---------------------------------------------------------------------------
// Book lines: moves from start (even=N engine's turn), then engine's response
// ---------------------------------------------------------------------------
typedef struct {
    const char* moves;
    const char* response;
} BookLine;

static BookLine lines[] = {

    // ===== Engine as White (even move count = white to move) =====
    {"",                                            "e2e4"},

    // 1.e4 responses (white to move after black's reply)
    {"e2e4 e7e5",                                   "g1f3"},
    {"e2e4 c7c5",                                   "g1f3"},
    {"e2e4 e7e6",                                   "d2d4"},
    {"e2e4 c7c6",                                   "d2d4"},
    {"e2e4 d7d5",                                   "e4d5"},
    {"e2e4 g8f6",                                   "e4e5"},
    {"e2e4 d7d6",                                   "d2d4"},
    {"e2e4 g7g6",                                   "d2d4"},
    {"e2e4 b8c6",                                   "d2d4"},

    // Spanish: 1.e4 e5 2.Nf3 Nc6 3.Bb5
    {"e2e4 e7e5 g1f3 b8c6",                         "f1b5"},
    // 3.Bb5 a6 4.Ba4
    {"e2e4 e7e5 g1f3 b8c6 f1b5 a7a6",              "b5a4"},
    // 4.Ba4 Nf6 5.O-O
    {"e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6",   "e1g1"},
    // 5.O-O Be7 6.Re1
    {"e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6 e1g1 f8e7", "f1e1"},

    // Italian: 1.e4 e5 2.Nf3 Nc6 3.Bc4 Bc5 4.c3
    {"e2e4 e7e5 g1f3 b8c6 f1c4 f8c5",              "c2c3"},

    // Petrov: 1.e4 e5 2.Nf3 Nf6
    {"e2e4 e7e5 g1f3 g8f6",                         "f3e5"},

    // Sicilian: 1.e4 c5 2.Nf3 d6 3.d4 cxd4 4.Nxd4 Nf6 5.Nc3
    {"e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6",   "b1c3"},
    // Sicilian 2...Nc6 5.Nc3 after black's reply
    {"e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g8f6",   "b1c3"},
    {"e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 e7e5",   "b1c3"},

    // French: Tarrasch 3.Nd2
    {"e2e4 e7e6 d2d4 d7d5",                         "b1d2"},
    {"e2e4 e7e6 d2d4 d7d5 b1d2 g8f6",              "e4e5"},
    // French: Classical 3.Nc3 Nf6 4.Bg5
    {"e2e4 e7e6 d2d4 d7d5 b1c3 g8f6",              "c1g5"},

    // Caro-Kann: 3.Nc3 dxe4 4.Nxe4
    {"e2e4 c7c6 d2d4 d7d5",                         "b1c3"},
    {"e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 c8f5",   "e4g3"},

    // Scandinavian: 2.exd5 Qxd5 3.Nc3
    {"e2e4 d7d5 e4d5 d8d5",                         "b1c3"},
    // 3...Qa5 4.d4
    {"e2e4 d7d5 e4d5 d8d5 b1c3 d5a5",              "d2d4"},

    // Alekhine: 2.e5 Nd5 3.d4
    {"e2e4 g8f6 e4e5 f6d5",                         "d2d4"},
    // 3...d6 4.c4 Nb6 5.exd6
    {"e2e4 g8f6 e4e5 f6d5 d2d4 d7d6",              "c2c4"},

    // Pirc: 1.e4 d6 2.d4 Nf6 3.Nc3
    {"e2e4 d7d6 d2d4 g8f6",                         "b1c3"},
    // 3...g6 4.Nf3
    {"e2e4 d7d6 d2d4 g8f6 b1c3 g7g6",              "g1f3"},

    // Modern: 1.e4 g6 2.d4 Bg7 3.Nc3
    {"e2e4 g7g6 d2d4 f8g7",                         "b1c3"},

    // 1.d4 mainlines
    {"d2d4 d7d5",                                   "c2c4"},
    {"d2d4 g8f6",                                   "c2c4"},
    {"d2d4 e7e6",                                   "c2c4"},
    {"d2d4 c7c5",                                   "d4c5"},
    {"d2d4 f7f5",                                   "c2c4"},

    // QGD: 1.d4 d5 2.c4 e6 3.Nc3 Nf6 4.Bg5
    {"d2d4 d7d5 c2c4 e7e6",                         "b1c3"},
    {"d2d4 d7d5 c2c4 e7e6 b1c3 g8f6",              "c1g5"},

    // Slav: 1.d4 d5 2.c4 c6 3.Nf3 Nf6 4.Nc3
    {"d2d4 d7d5 c2c4 c7c6",                         "g1f3"},
    {"d2d4 d7d5 c2c4 c7c6 g1f3 g8f6",              "b1c3"},

    // Nimzo-Indian: 1.d4 Nf6 2.c4 e6 3.Nc3 Bb4 4.e3
    {"d2d4 g8f6 c2c4 e7e6",                         "b1c3"},
    {"d2d4 g8f6 c2c4 e7e6 b1c3 f8b4",              "e2e3"},

    // QID: 1.d4 Nf6 2.c4 e6 3.Nf3 b6 4.g3 Bb7 5.Bg2
    {"d2d4 g8f6 c2c4 e7e6 g1f3 b7b6",              "g2g3"},

    // KID: 1.d4 Nf6 2.c4 g6 3.Nc3 Bg7 4.e4 d6 5.Be2
    {"d2d4 g8f6 c2c4 g7g6 b1c3 f8g7",              "e2e4"},
    {"d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6",   "f1e2"},

    // Benoni: 1.d4 c5 2.d5 e6 3.Nc3
    {"d2d4 c7c5 d4d5 e7e6",                         "b1c3"},

    // ===== Engine as Black (odd move count = black to move) =====

    // vs 1.e4
    {"e2e4",                                         "e7e5"},
    // 2.Nf3 Nc6
    {"e2e4 e7e5 g1f3",                               "b8c6"},
    // Spanish: 3.Bb5 a6 4.Ba4 Nf6
    {"e2e4 e7e5 g1f3 b8c6 f1b5",                    "a7a6"},
    {"e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4",          "g8f6"},
    // Italian: 3.Bc4 Bc5
    {"e2e4 e7e5 g1f3 b8c6 f1c4",                    "f8c5"},
    // Scotch: 3.d4 exd4 4.Nxd4
    {"e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4",         "g8f6"},
    // Four Knights: 3.Nc3 Nf6
    {"e2e4 e7e5 g1f3 b8c6 b1c3",                    "g8f6"},

    // vs 1.e4 c5 (if engine plays Sicilian as black)
    // Already covered by 1...e5 above, but adding a Sicilian option
    // will not work since position hash is same. Only keeps first.

    // vs 1.d4
    {"d2d4",                                         "g8f6"},
    // 2.c4 e6
    {"d2d4 g8f6 c2c4",                               "e7e6"},
    // Nimzo: 3.Nc3 Bb4
    {"d2d4 g8f6 c2c4 e7e6 b1c3",                    "f8b4"},
    // QID: 3.Nf3 b6
    {"d2d4 g8f6 c2c4 e7e6 g1f3",                    "b7b6"},
    // KID: 2.c4 g6 3.Nc3 Bg7
    {"d2d4 g8f6 c2c4",                               "g7g6"},
    {"d2d4 g8f6 c2c4 g7g6 b1c3",                    "f8g7"},

    // vs 1.c4
    {"c2c4",                                         "e7e5"},

    // vs 1.Nf3
    {"g1f3",                                         "d7d5"},
};

void book_init(void) {
    Board b;
    board_init(&b);
    U64 sideKey = board_get_side_key();

    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); i++) {
        board_reset(&b);
        const char* moves = lines[i].moves;
        int numMoves = 0;

        if (moves && *moves) {
            char buf[256];
            strncpy(buf, moves, sizeof(buf) - 1);
            buf[sizeof(buf) - 1] = '\0';

            char* tok = strtok(buf, " ");
            while (tok) {
                int fr, fc, tr, tc;
                if (parseUCI(tok, &fr, &fc, &tr, &tc)) {
                    board_make_move(&b, fr, fc, tr, tc, 0);
                    numMoves++;
                }
                tok = strtok(NULL, " ");
            }
        }

        PieceColor sideToMove = (numMoves % 2 == 0) ? PIECE_WHITE : PIECE_BLACK;
        U64 posHash = b.hash ^ (sideToMove == PIECE_BLACK ? sideKey : 0);

        if (bookCount < 256 && parseUCI(lines[i].response,
                &book[bookCount].fr, &book[bookCount].fc,
                &book[bookCount].tr, &book[bookCount].tc)) {
            book[bookCount].hash = posHash;
            bookCount++;
        }
    }

    board_destroy(&b);
}

bool book_probe(const Board* board, PieceColor color,
                int* outFromRow, int* outFromCol,
                int* outToRow, int* outToCol) {
    U64 posHash = board->hash ^ (color == PIECE_BLACK ? board_get_side_key() : 0);

    for (int i = 0; i < bookCount; i++) {
        if (book[i].hash == posHash) {
            *outFromRow = book[i].fr;
            *outFromCol = book[i].fc;
            *outToRow = book[i].tr;
            *outToCol = book[i].tc;
            return true;
        }
    }
    return false;
}
