#ifndef GUI_H
#define GUI_H

#include "board.h"
#include "raylib.h"
#include <pthread.h>

typedef enum { MODE_PVP, MODE_PVE_WHITE, MODE_PVE_BLACK } GameMode;

typedef struct {
    Board copy;
    PieceColor color;
    int fromRow, fromCol, toRow, toCol, promoType;
    bool done;
} EngineJob;

typedef struct {
    Board board;
    PieceColor currentPlayer;
    bool gameOver;
    char message[256];
    Font font;
    int ww, wh;
    int bx, by, sq, fs;
    bool selActive;
    int selRow, selCol;
    MoveList selMoves;
    GameMode mode;
    bool modeSelected;
    bool flipBoard;
    bool engineThreadRunning;
    pthread_t engineThread;
    EngineJob engineJob;
    bool promotionPending;
    int promoFromRow, promoFromCol, promoToRow, promoToCol;
} Gui;

void gui_init(Gui* g);
void gui_run(Gui* g);
void gui_destroy(Gui* g);

#endif
