#include "gui.h"
#include "engine.h"
#include <stdio.h>

static const char* letter(Type t) {
    switch (t) {
        case KING:   return "K";
        case QUEEN:  return "Q";
        case ROOK:   return "R";
        case BISHOP: return "B";
        case KNIGHT: return "N";
        case PAWN:   return "P";
    }
    return "?";
}

static int sy(Gui* g, int boardRow) { return g->flipBoard ? 7 - boardRow : boardRow; }
static int sx(Gui* g, int boardCol) { return g->flipBoard ? 7 - boardCol : boardCol; }

void gui_init(Gui* g) {
    g->currentPlayer = PIECE_WHITE;
    g->gameOver = false;
    g->message[0] = '\0';
    g->selActive = false;
    g->selRow = -1;
    g->selCol = -1;
    g->selMoves.count = 0;
    g->modeSelected = false;
    g->flipBoard = false;
    g->engineThreadRunning = false;
    g->promotionPending = false;
    engine_init();
    board_init(&g->board);
}

void gui_destroy(Gui* g) {
    UnloadFont(g->font);
    board_destroy(&g->board);
}

static void layout(Gui* g) {
    g->ww = GetScreenWidth();
    g->wh = GetScreenHeight();
    g->sq = (g->ww - 40) / 8;
    int sqh = (g->wh - 140) / 8;
    if (sqh < g->sq) g->sq = sqh;
    if (g->sq < 40) g->sq = 40;
    g->bx = (g->ww - g->sq * 8) / 2;
    g->by = (g->wh - g->sq * 8) / 2 + 10;
    g->fs = g->sq * 9 / 16;
}

static void drawBoard(Gui* g) {
    for (int r = 0; r < 8; ++r) {
        int dy = sy(g, r);
        for (int c = 0; c < 8; ++c) {
            int dx = sx(g, c);
            Color clr = (dy + dx) % 2 == 0
                ? (Color){240, 217, 181, 255}
                : (Color){181, 117, 99, 255};
            DrawRectangle(g->bx + dx * g->sq, g->by + dy * g->sq, g->sq, g->sq, clr);
        }
    }
}

static void drawCoordinates(Gui* g) {
    int cs = g->fs / 4;
    Color clr = {50, 50, 50, 160};
    for (int c = 0; c < 8; ++c) {
        int dx = sx(g, c);
        char label[2] = {(char)('a' + (g->flipBoard ? 7 - c : c)), '\0'};
        Vector2 sz = MeasureTextEx(g->font, label, (float)cs, 0);
        DrawTextEx(g->font, label,
            (Vector2){(float)(g->bx + dx * g->sq + g->sq / 2 - sz.x / 2),
                      (float)(g->by + 8 * g->sq + 4)},
            (float)cs, 0, clr);
    }
    for (int r = 0; r < 8; ++r) {
        int dy = sy(g, r);
        char label[2] = {(char)('8' - r), '\0'};
        Vector2 sz = MeasureTextEx(g->font, label, (float)cs, 0);
        DrawTextEx(g->font, label,
            (Vector2){(float)(g->bx - (int)sz.x - 6),
                      (float)(g->by + dy * g->sq + g->sq / 2 - (int)sz.y / 2)},
            (float)cs, 0, clr);
    }
}

static void drawHighlights(Gui* g) {
    if (g->selActive) {
        int dy = sy(g, g->selRow);
        int dx = sx(g, g->selCol);
        DrawRectangle(g->bx + dx * g->sq, g->by + dy * g->sq,
                      g->sq, g->sq, (Color){255, 220, 60, 55});
        DrawRectangleLines(g->bx + dx * g->sq, g->by + dy * g->sq,
                           g->sq, g->sq, (Color){255, 220, 60, 200});
        int dot = g->sq / 7;
        int gap = g->sq / 12 + 1;
        for (int i = 0; i < g->selMoves.count; ++i) {
            int r = g->selMoves.moves[i][0];
            int c = g->selMoves.moves[i][1];
            int my = sy(g, r);
            int mx = sx(g, c);
            if (board_at(&g->board, r, c)) {
                DrawRectangleLines(g->bx + mx * g->sq + gap, g->by + my * g->sq + gap,
                                   g->sq - gap * 2, g->sq - gap * 2,
                                   (Color){220, 50, 50, 170});
            } else {
                DrawCircle(g->bx + mx * g->sq + g->sq / 2,
                           g->by + my * g->sq + g->sq / 2,
                           (float)dot, (Color){50, 50, 50, 130});
            }
        }
    }
    if (board_is_in_check(&g->board, g->currentPlayer) && !g->gameOver) {
        int kr, kc;
        board_find_king(&g->board, g->currentPlayer, &kr, &kc);
        int dy = sy(g, kr);
        int dx = sx(g, kc);
        DrawRectangle(g->bx + dx * g->sq, g->by + dy * g->sq, g->sq, g->sq,
                      (Color){255, 50, 50, 70});
    }
}

static void drawPieces(Gui* g) {
    int r = g->sq / 2 - g->sq / 7;
    for (int row = 0; row < 8; ++row) {
        int dy = sy(g, row);
        for (int col = 0; col < 8; ++col) {
            Piece* p = board_at(&g->board, row, col);
            if (!p) continue;
            int dx = sx(g, col);
            int cx = g->bx + dx * g->sq + g->sq / 2;
            int cy = g->by + dy * g->sq + g->sq / 2;
            bool white = p->color == PIECE_WHITE;
            DrawCircle(cx + 2, cy + 2, r, (Color){0, 0, 0, 50});
            Color body = white ? (Color){242, 232, 215, 255}
                               : (Color){55, 55, 55, 255};
            DrawCircle(cx, cy, r, body);
            Color outline = white ? (Color){170, 150, 120, 255}
                                   : (Color){180, 180, 180, 220};
            DrawCircleLines(cx, cy, r, outline);
            Color fg = white ? (Color){40, 25, 10, 255}
                              : (Color){245, 245, 245, 255};
            const char* ch = letter(p->type);
            Vector2 sz = MeasureTextEx(g->font, ch, (float)g->fs, 0);
            DrawTextEx(g->font, ch,
                (Vector2){(float)cx - sz.x / 2, (float)cy - sz.y / 2 - 2},
                (float)g->fs, 0, fg);
        }
    }
}

static const char* modeName(GameMode m) {
    switch (m) {
        case MODE_PVP: return "2-Player";
        case MODE_PVE_WHITE: return "vs Engine (You: White)";
        case MODE_PVE_BLACK: return "vs Engine (You: Black)";
    }
    return "";
}

static void drawStatus(Gui* g) {
    int y = g->by + 8 * g->sq + 16;
    if (g->gameOver) {
        int tw = MeasureText(g->message, 30);
        DrawText(g->message, (g->ww - tw) / 2, y, 30,
                 (Color){255, 200, 50, 255});
    } else if (g->engineThreadRunning) {
        const char* think = "Engine thinking...";
        int tw = MeasureText(think, 26);
        DrawText(think, (g->ww - tw) / 2, y, 26,
                 (Color){150, 200, 255, 255});
    } else {
        const char* turn = (g->currentPlayer == PIECE_WHITE)
            ? "White to move" : "Black to move";
        int tw = MeasureText(turn, 26);
        DrawText(turn, (g->ww - tw) / 2, y, 26,
                 (Color){235, 235, 235, 255});
    }
    int hy = g->by - 30;
    char hint[128];
    snprintf(hint, sizeof(hint), "[R] Restart    [U] Undo    %s", modeName(g->mode));
    int hw = MeasureText(hint, 16);
    DrawText(hint, (g->ww - hw) / 2, hy, 16,
             (Color){150, 150, 150, 255});
    if (!g->gameOver && board_is_in_check(&g->board, g->currentPlayer)) {
        int cw = MeasureText("CHECK!", 30);
        DrawText("CHECK!", (g->ww - cw) / 2, y + 28, 30,
                 (Color){255, 70, 70, 255});
    }
    if (g->gameOver) {
        DrawRectangle(0, g->by + g->sq * 8 / 2 - 40, g->ww, 80,
                      (Color){0, 0, 0, 210});
        int tw = MeasureText(g->message, 36);
        DrawText(g->message, (g->ww - tw) / 2,
                 g->by + g->sq * 8 / 2 - 14, 36,
                 (Color){255, 200, 50, 255});
    }
}

static void drawModeSelection(Gui* g) {
    DrawRectangle(0, 0, g->ww, g->wh, (Color){0, 0, 0, 220});
    const char* title = "Select Game Mode";
    int tw = MeasureText(title, 48);
    DrawText(title, (g->ww - tw) / 2, g->wh / 2 - 160, 48,
             (Color){255, 255, 255, 255});
    const char* opts[] = {
        "Press 1  -  2-Player",
        "Press 2  -  Play vs Engine (You are White)",
        "Press 3  -  Play vs Engine (You are Black)"
    };
    for (int i = 0; i < 3; i++) {
        int tw2 = MeasureText(opts[i], 28);
        DrawText(opts[i], (g->ww - tw2) / 2, g->wh / 2 - 60 + i * 60, 28,
                 (Color){220, 220, 220, 255});
    }
}

static void handleClick(Gui* g, int mx, int my) {
    if (mx < g->bx || mx >= g->bx + 8 * g->sq
        || my < g->by || my >= g->by + 8 * g->sq)
        return;
    int sc = (mx - g->bx) / g->sq;
    int sr = (my - g->by) / g->sq;
    int r = g->flipBoard ? 7 - sr : sr;
    int c = g->flipBoard ? 7 - sc : sc;
    if (!g->selActive) {
        Piece* p = board_at(&g->board, r, c);
        if (p && p->color == g->currentPlayer) {
            g->selActive = true;
            g->selRow = r;
            g->selCol = c;
            board_get_legal_moves(&g->board, r, c, &g->selMoves);
        }
        return;
    }
    if (r == g->selRow && c == g->selCol) {
        g->selActive = false;
        return;
    }
    Piece* p = board_at(&g->board, r, c);
    if (p && p->color == g->currentPlayer) {
        g->selRow = r;
        g->selCol = c;
        board_get_legal_moves(&g->board, r, c, &g->selMoves);
        return;
    }
    for (int i = 0; i < g->selMoves.count; ++i) {
        int tr = g->selMoves.moves[i][0];
        int tc = g->selMoves.moves[i][1];
        if (tr == r && tc == c) {
            Piece* moving = board_at(&g->board, g->selRow, g->selCol);
            if (moving && moving->type == PAWN && (tr == 0 || tr == 7)) {
                g->promotionPending = true;
                g->promoFromRow = g->selRow; g->promoFromCol = g->selCol;
                g->promoToRow = tr; g->promoToCol = tc;
                return;
            }
            board_make_move(&g->board, g->selRow, g->selCol, tr, tc, 0);
            g->selActive = false;
            g->currentPlayer = opponent(g->currentPlayer);
            g->message[0] = '\0';
            if (board_is_checkmate(&g->board, g->currentPlayer)) {
                const char* winner = (g->currentPlayer == PIECE_WHITE) ? "Black" : "White";
                snprintf(g->message, sizeof(g->message), "Checkmate! %s wins!", winner);
                g->gameOver = true;
            } else if (board_is_stalemate(&g->board, g->currentPlayer)) {
                snprintf(g->message, sizeof(g->message), "Stalemate - Draw");
                g->gameOver = true;
            }
            return;
        }
    }
    g->selActive = false;
}

static void* engine_thread_func(void* arg) {
    EngineJob* job = (EngineJob*)arg;
    engine_best_move(&job->copy, job->color,
                     &job->fromRow, &job->fromCol,
                     &job->toRow, &job->toCol,
                     &job->promoType);
    job->done = true;
    return NULL;
}

static void cancelEngine(Gui* g) {
    if (!g->engineThreadRunning) return;
    engine_cancel();
    pthread_join(g->engineThread, NULL);
    board_clear(&g->engineJob.copy);
    g->engineThreadRunning = false;
}

static void checkEngineResult(Gui* g) {
    if (!g->engineThreadRunning) return;
    if (!g->engineJob.done) return;

    pthread_join(g->engineThread, NULL);
    g->engineThreadRunning = false;

    int fr = g->engineJob.fromRow;
    int fc = g->engineJob.fromCol;
    int tr = g->engineJob.toRow;
    int tc = g->engineJob.toCol;
    int pt = g->engineJob.promoType;

    board_clear(&g->engineJob.copy);

    if (fr == 0 && fc == 0 && tr == 0 && tc == 0) {
        if (board_is_checkmate(&g->board, g->currentPlayer)) {
            const char* winner = (g->currentPlayer == PIECE_WHITE) ? "Black" : "White";
            snprintf(g->message, sizeof(g->message), "Checkmate! %s wins!", winner);
            g->gameOver = true;
        } else if (board_is_stalemate(&g->board, g->currentPlayer)) {
            snprintf(g->message, sizeof(g->message), "Stalemate - Draw");
            g->gameOver = true;
        }
        return;
    }

    board_make_move(&g->board, fr, fc, tr, tc, pt);
    g->currentPlayer = opponent(g->currentPlayer);

    if (board_is_checkmate(&g->board, g->currentPlayer)) {
        const char* winner = (g->currentPlayer == PIECE_WHITE) ? "Black" : "White";
        snprintf(g->message, sizeof(g->message), "Checkmate! %s wins!", winner);
        g->gameOver = true;
    } else if (board_is_stalemate(&g->board, g->currentPlayer)) {
        snprintf(g->message, sizeof(g->message), "Stalemate - Draw");
        g->gameOver = true;
    }
}

static void startEngine(Gui* g) {
    PieceColor engineColor = (g->mode == MODE_PVE_BLACK) ? PIECE_WHITE : PIECE_BLACK;
    if (g->currentPlayer != engineColor) return;
    if (g->gameOver) return;
    if (g->engineThreadRunning) return;

    g->selActive = false;
    board_copy(&g->engineJob.copy, &g->board);
    g->engineJob.color = engineColor;
    g->engineJob.done = false;
    g->engineThreadRunning = true;
    pthread_create(&g->engineThread, NULL, engine_thread_func, &g->engineJob);
}

static void promoteTo(Gui* g, Type promo) {
    board_make_move(&g->board, g->promoFromRow, g->promoFromCol,
                    g->promoToRow, g->promoToCol, promo);
    g->promotionPending = false;
    g->selActive = false;
    g->currentPlayer = opponent(g->currentPlayer);
    g->message[0] = '\0';
    if (board_is_checkmate(&g->board, g->currentPlayer)) {
        const char* winner = (g->currentPlayer == PIECE_WHITE) ? "Black" : "White";
        snprintf(g->message, sizeof(g->message), "Checkmate! %s wins!", winner);
        g->gameOver = true;
    } else if (board_is_stalemate(&g->board, g->currentPlayer)) {
        snprintf(g->message, sizeof(g->message), "Stalemate - Draw");
        g->gameOver = true;
    }
}

static void drawPromotionDialog(Gui* g) {
    int w = 320, h = 100;
    int x = (g->ww - w) / 2, y = (g->wh - h) / 2;
    DrawRectangle(0, 0, g->ww, g->wh, (Color){0, 0, 0, 180});
    DrawRectangle(x, y, w, h, (Color){40, 40, 40, 255});
    DrawRectangleLines(x, y, w, h, (Color){200, 200, 200, 255});
    const char* txt = "Promote pawn to:  Q  R  B  N";
    int tw = MeasureText(txt, 24);
    DrawText(txt, (g->ww - tw) / 2, y + 30, 24, (Color){235, 235, 235, 255});
}

void gui_run(Gui* g) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(900, 960, "Chess");
    SetTargetFPS(60);

    g->font = LoadFontEx("/usr/share/fonts/TTF/DejaVuSans.ttf", 64, NULL, 0);
    if (g->font.texture.id == 0)
        g->font = GetFontDefault();

    while (!WindowShouldClose()) {
        if (!g->modeSelected) {
            if (IsKeyPressed(KEY_ONE))    { g->mode = MODE_PVP; g->modeSelected = 1; }
            if (IsKeyPressed(KEY_TWO))    { g->mode = MODE_PVE_WHITE; g->modeSelected = 1; }
            if (IsKeyPressed(KEY_THREE))  { g->mode = MODE_PVE_BLACK; g->modeSelected = 1; }
            if (g->modeSelected) {
                g->flipBoard = (g->mode == MODE_PVE_BLACK);
                if (g->mode == MODE_PVE_BLACK) startEngine(g);
            }
            layout(g);
            BeginDrawing();
            ClearBackground((Color){40, 40, 40, 255});
            drawModeSelection(g);
            EndDrawing();
            continue;
        }

        if (g->promotionPending) {
            if (IsKeyPressed(KEY_Q)) { promoteTo(g, QUEEN); }
            else if (IsKeyPressed(KEY_R)) { promoteTo(g, ROOK); }
            else if (IsKeyPressed(KEY_B)) { promoteTo(g, BISHOP); }
            else if (IsKeyPressed(KEY_N)) { promoteTo(g, KNIGHT); }
        }

        if (IsKeyPressed(KEY_R)) {
            cancelEngine(g);
            board_reset(&g->board);
            g->currentPlayer = PIECE_WHITE;
            g->gameOver = false;
            g->message[0] = '\0';
            g->selActive = false;
            g->modeSelected = 0;
        }
        if (IsKeyPressed(KEY_U) && !g->gameOver && !g->engineThreadRunning) {
            board_undo_move(&g->board);
            g->currentPlayer = opponent(g->currentPlayer);
            g->message[0] = '\0';
            g->selActive = false;
        }
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !g->gameOver && !g->engineThreadRunning) {
            Vector2 m = GetMousePosition();
            handleClick(g, (int)m.x, (int)m.y);
        }

        if (!g->gameOver && !g->engineThreadRunning) {
            if (g->mode != MODE_PVP) startEngine(g);
        }

        checkEngineResult(g);

        layout(g);

        BeginDrawing();
        ClearBackground((Color){40, 40, 40, 255});
        drawBoard(g);
        drawCoordinates(g);
        drawHighlights(g);
        drawPieces(g);
        drawStatus(g);
        if (g->promotionPending) drawPromotionDialog(g);
        EndDrawing();
    }

    cancelEngine(g);
    CloseWindow();
}
