#include "game.h"
#include <stdio.h>
#include <string.h>

void game_init(Game* g) {
    board_init(&g->board);
    g->currentPlayer = PIECE_WHITE;
    g->moveCount = 1;
}

static char pieceChar(const Piece* p) {
    if (!p) return '.';
    static const char whitePieces[] = {'P', 'N', 'B', 'R', 'Q', 'K'};
    static const char blackPieces[] = {'p', 'n', 'b', 'r', 'q', 'k'};
    return (p->color == PIECE_WHITE) ? whitePieces[p->type] : blackPieces[p->type];
}

static void squareName(int row, int col, char* out) {
    out[0] = (char)('a' + col);
    out[1] = (char)('8' - row);
    out[2] = '\0';
}

static void printBoard(const Game* g) {
    printf("\n  a b c d e f g h\n");
    for (int r = 0; r < BOARD_SIZE; ++r) {
        printf("%d ", 8 - r);
        for (int c = 0; c < BOARD_SIZE; ++c)
            printf("%c ", pieceChar(board_at(&g->board, r, c)));
        printf("%d\n", 8 - r);
    }
    printf("  a b c d e f g h\n\n");
}

static void printTurn(const Game* g) {
    printf("Turn %d - %s to move.\n", g->moveCount,
           g->currentPlayer == PIECE_WHITE ? "White" : "Black");
}

static void printHelp(void) {
    printf("\nCommands:\n"
           "  e2e4     Move from e2 to e4\n"
           "  e7e8q    Move e7 to e8 and promote to queen\n"
           "  O-O      Castle kingside\n"
           "  O-O-O    Castle queenside\n"
           "  undo     Undo last move\n"
           "  help     Show this help\n"
           "  quit     Exit the game\n\n");
}

static bool parseMove(const char* input, int* fromRow, int* fromCol,
                      int* toRow, int* toCol) {
    if (strlen(input) < 4) return false;
    *fromCol = input[0] - 'a';
    *fromRow = '8' - input[1];
    *toCol = input[2] - 'a';
    *toRow = '8' - input[3];
    return board_is_in_bounds(*fromRow, *fromCol)
        && board_is_in_bounds(*toRow, *toCol);
}

void game_run(Game* g) {
    printf("=== Chess ===\n");
    printHelp();

    char input[256];

    while (true) {
        printBoard(g);
        printTurn(g);
        printf("> ");
        if (!fgets(input, sizeof(input), stdin)) break;

        size_t len = strlen(input);
        if (len > 0 && input[len - 1] == '\n') input[len - 1] = '\0';
        if (input[0] == '\0') continue;

        if (strcmp(input, "quit") == 0 || strcmp(input, "q") == 0) {
            printf("Thanks for playing!\n");
            break;
        }
        if (strcmp(input, "help") == 0 || strcmp(input, "h") == 0) {
            printHelp();
            continue;
        }
        if (strcmp(input, "undo") == 0) {
            board_undo_move(&g->board);
            g->currentPlayer = opponent(g->currentPlayer);
            if (g->moveCount > 1) g->moveCount--;
            continue;
        }

        if (strcmp(input, "O-O") == 0 || strcmp(input, "o-o") == 0
            || strcmp(input, "0-0") == 0) {
            int row = (g->currentPlayer == PIECE_WHITE) ? 7 : 0;
            Piece* king = board_at(&g->board, row, 4);
            if (king && king->type == KING && king->color == g->currentPlayer) {
                MoveList legal;
                board_get_legal_moves(&g->board, row, 4, &legal);
                bool canCastle = false;
                for (int i = 0; i < legal.count; ++i)
                    if (legal.moves[i][0] == row && legal.moves[i][1] == 6)
                        { canCastle = true; break; }
                if (canCastle) {
                    board_make_move(&g->board, row, 4, row, 6, 0);
                    g->currentPlayer = opponent(g->currentPlayer);
                    g->moveCount++;
                    continue;
                }
            }
            printf("Kingside castling not available.\n");
            continue;
        }
        if (strcmp(input, "O-O-O") == 0 || strcmp(input, "o-o-o") == 0
            || strcmp(input, "0-0-0") == 0) {
            int row = (g->currentPlayer == PIECE_WHITE) ? 7 : 0;
            Piece* king = board_at(&g->board, row, 4);
            if (king && king->type == KING && king->color == g->currentPlayer) {
                MoveList legal;
                board_get_legal_moves(&g->board, row, 4, &legal);
                bool canCastle = false;
                for (int i = 0; i < legal.count; ++i)
                    if (legal.moves[i][0] == row && legal.moves[i][1] == 2)
                        { canCastle = true; break; }
                if (canCastle) {
                    board_make_move(&g->board, row, 4, row, 2, 0);
                    g->currentPlayer = opponent(g->currentPlayer);
                    g->moveCount++;
                    continue;
                }
            }
            printf("Queenside castling not available.\n");
            continue;
        }

        int fr, fc, tr, tc;
        if (!parseMove(input, &fr, &fc, &tr, &tc)) {
            printf("Invalid format. Use e2e4 or 'help'.\n");
            continue;
        }

        Piece* piece = board_at(&g->board, fr, fc);
        if (!piece) {
            char name[4];
            squareName(fr, fc, name);
            printf("No piece at %s.\n", name);
            continue;
        }
        if (piece->color != g->currentPlayer) {
            printf("That's not your piece.\n");
            continue;
        }

        MoveList legal;
        board_get_legal_moves(&g->board, fr, fc, &legal);
        bool valid = false;
        for (int i = 0; i < legal.count; ++i)
            if (legal.moves[i][0] == tr && legal.moves[i][1] == tc)
                { valid = true; break; }

        if (!valid) {
            printf("Illegal move.\n");
            continue;
        }

        Type promo = 0;
        Piece* moving = board_at(&g->board, fr, fc);
        if (moving && moving->type == PAWN && (tr == 0 || tr == 7)) {
            if (strlen(input) >= 5) {
                switch (input[4]) {
                    case 'q': case 'Q': promo = QUEEN; break;
                    case 'r': case 'R': promo = ROOK; break;
                    case 'b': case 'B': promo = BISHOP; break;
                    case 'n': case 'N': promo = KNIGHT; break;
                }
            }
            if (!promo) promo = QUEEN;
        }
        board_make_move(&g->board, fr, fc, tr, tc, promo);

        PieceColor next = opponent(g->currentPlayer);
        if (board_is_checkmate(&g->board, next)) {
            printBoard(g);
            printf("Checkmate! %s wins!\n",
                   g->currentPlayer == PIECE_WHITE ? "White" : "Black");
            break;
        }
        if (board_is_stalemate(&g->board, next)) {
            printBoard(g);
            printf("Stalemate! It's a draw.\n");
            break;
        }
        if (board_is_in_check(&g->board, next)) {
            printf("Check!\n");
        }

        g->currentPlayer = next;
        if (g->currentPlayer == PIECE_WHITE) g->moveCount++;
    }
}
