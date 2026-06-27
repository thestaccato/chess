#include "engine.h"
#include "book.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

#define INF 1000000
#define MATE 99000
#define MAX_PLY 64

#define TT_EXACT 1
#define TT_ALPHA 2
#define TT_BETA 3
#define TT_SIZE_BITS 20
#define TT_SIZE (1 << TT_SIZE_BITS)
#define TT_MASK (TT_SIZE - 1)

typedef struct {
    U64 key;
    uint32_t move;
    int16_t score;
    uint8_t depth;
    uint8_t flags;
} TTEntry;

static const int PVAL[] = {100, 320, 330, 500, 900, 0};
static const int PHASE_WEIGHT[] = {0, 1, 1, 2, 4, 0};

// Opening PST (white POV, row 0 = rank 8)
static const int PST_OP[6][64] = {
{0,0,0,0,0,0,0,0,50,50,50,50,50,50,50,50,10,10,20,30,30,20,10,10,5,5,10,25,25,10,5,5,0,0,0,20,20,0,0,0,5,-5,-10,0,0,-10,-5,5,5,10,10,-20,-20,10,10,5,0,0,0,0,0,0,0,0},
{-50,-40,-30,-30,-30,-30,-40,-50,-40,-20,0,0,0,0,-20,-40,-30,0,10,15,15,10,0,-30,-30,5,15,20,20,15,5,-30,-30,0,15,20,20,15,0,-30,-30,5,10,15,15,10,5,-30,-40,-20,0,5,5,0,-20,-40,-50,-40,-30,-30,-30,-30,-40,-50},
{-20,-10,-10,-10,-10,-10,-10,-20,-10,0,0,0,0,0,0,-10,-10,0,5,10,10,5,0,-10,-10,5,5,10,10,5,5,-10,-10,0,10,10,10,10,0,-10,-10,10,10,10,10,10,10,-10,-10,5,0,0,0,0,5,-10,-20,-10,-10,-10,-10,-10,-10,-20},
{0,0,0,0,0,0,0,0,5,10,10,10,10,10,10,5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,0,0,0,5,5,0,0,0},
{-20,-10,-10,-5,-5,-10,-10,-20,-10,0,0,0,0,0,0,-10,-10,0,5,5,5,5,0,-10,-5,0,5,5,5,5,0,-5,0,0,5,5,5,5,0,-5,-10,5,5,5,5,5,0,-10,-10,0,5,0,0,0,0,-10,-20,-10,-10,-5,-5,-10,-10,-20},
{-30,-40,-40,-50,-50,-40,-40,-30,-30,-40,-40,-50,-50,-40,-40,-30,-30,-40,-40,-50,-50,-40,-40,-30,-20,-30,-30,-40,-40,-30,-30,-20,-10,-20,-20,-20,-20,-20,-20,-10,20,20,0,0,0,0,20,20,20,30,10,0,0,10,30,20}
};

// Endgame PST (white POV) — king centralizes, minor pieces become more active
static const int PST_EG[6][64] = {
{0,0,0,0,0,0,0,0,80,80,80,80,80,80,80,80,50,50,50,50,50,50,50,50,30,30,30,30,30,30,30,30,20,20,20,20,20,20,20,20,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,0,0,0,0,0,0,0,0},
{-50,-40,-30,-30,-30,-30,-40,-50,-40,-20,0,0,0,0,-20,-40,-30,0,10,15,15,10,0,-30,-30,5,15,20,20,15,5,-30,-30,0,15,20,20,15,0,-30,-30,5,10,15,15,10,5,-30,-40,-20,0,5,5,0,-20,-40,-50,-40,-30,-30,-30,-30,-40,-50},
{-20,-10,-10,-10,-10,-10,-10,-20,-10,0,0,0,0,0,0,-10,-10,0,5,10,10,5,0,-10,-10,5,5,10,10,5,5,-10,-10,0,10,10,10,10,0,-10,-10,10,10,10,10,10,10,-10,-10,5,0,0,0,0,5,-10,-20,-10,-10,-10,-10,-10,-10,-20},
{0,0,0,0,0,0,0,0,5,10,10,10,10,10,10,5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,-5,0,0,0,0,0,0,-5,0,0,0,5,5,0,0,0},
{-20,-10,-10,-5,-5,-10,-10,-20,-10,0,0,0,0,5,0,-10,-10,0,5,5,5,5,0,-10,-5,0,5,5,5,5,0,-5,0,0,5,5,5,5,0,-5,-10,5,5,5,5,5,0,-10,-10,0,5,0,0,0,0,-10,-20,-10,-10,-5,-5,-10,-10,-20},
{50,40,30,20,20,30,40,50,30,20,10,0,0,10,20,30,30,10,20,30,30,20,10,30,30,10,30,40,40,30,10,30,30,10,30,40,40,30,10,30,30,10,20,30,30,20,10,30,30,30,0,0,0,0,30,30,50,30,30,30,30,30,30,50}
};

typedef struct { int fromRow, fromCol, toRow, toCol, score, promoType; } ScoredMove;

static TTEntry* tt;
static int nodes;
static clock_t startTime;
static double timeLimit;
static bool abortSearch;
static int killers[2][MAX_PLY];
static int history[2][64][64];
static int pvMoveFrom, pvMoveTo;
static U64 sideKey;

// ---------------------------------------------------------------------------
// Transposition Table
// ---------------------------------------------------------------------------
static void ttInit(void) {
    tt = calloc(TT_SIZE, sizeof(TTEntry));
}



static uint32_t packMove(int fr, int fc, int tr, int tc, int promo) {
    return (uint32_t)((fr & 7) | ((fc & 7) << 3) | ((tr & 7) << 6) | ((tc & 7) << 9) | ((promo & 7) << 12));
}

static void unpackMove(uint32_t m, int* fr, int* fc, int* tr, int* tc, int* promo) {
    *fr = m & 7;
    *fc = (m >> 3) & 7;
    *tr = (m >> 6) & 7;
    *tc = (m >> 9) & 7;
    *promo = (m >> 12) & 7;
}

static bool ttProbe(U64 hash, TTEntry** out) {
    TTEntry* e = &tt[hash & TT_MASK];
    if (e->key == hash && e->flags) {
        *out = e;
        return true;
    }
    *out = NULL;
    return false;
}

static void ttStore(U64 hash, int depth, int score, int flags,
                    int fr, int fc, int tr, int tc, int promoType) {
    TTEntry* e = &tt[hash & TT_MASK];
    e->key = hash;
    e->move = packMove(fr, fc, tr, tc, promoType);
    e->score = (int16_t)score;
    e->depth = (uint8_t)depth;
    e->flags = (uint8_t)flags;
}

// ---------------------------------------------------------------------------
// Evaluation
// ---------------------------------------------------------------------------
static int eval(const Board* board) {
    int score = 0;
    int pawnCount[2][8] = {{0}};
    int bishopCount[2] = {0};
    int kingPos[2][2] = {{-1, -1}, {-1, -1}};
    int phase = 0;

    // Compute game phase from non-pawn material
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            const Piece* p = board_at(board, r, c);
            if (!p) continue;
            int t = p->type;
            if (t != PAWN && t != KING) phase += PHASE_WEIGHT[t];
        }
    }
    if (phase > 24) phase = 24;

    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            const Piece* p = board_at(board, r, c);
            if (!p) continue;
            int cl = (p->color == PIECE_WHITE) ? 0 : 1;
            int t = p->type;
            int idx = (cl == 0) ? r * 8 + c : (7 - r) * 8 + c;
            int op = PVAL[t] + PST_OP[t][idx];
            int eg = PVAL[t] + PST_EG[t][idx];
            int v = (op * phase + eg * (24 - phase)) / 24;
            if (t == PAWN) pawnCount[cl][c]++;
            if (t == BISHOP) bishopCount[cl]++;
            if (t == KING) { kingPos[cl][0] = r; kingPos[cl][1] = c; }
            if (cl == 0) score += v; else score -= v;
        }
    }

    // Bishop pair
    if (bishopCount[0] >= 2) score += 30;
    if (bishopCount[1] >= 2) score -= 30;

    // Pawn structure: doubled and isolated pawns
    for (int c = 0; c < 8; c++) {
        if (pawnCount[0][c] > 1) score -= 15 * (pawnCount[0][c] - 1);
        if (pawnCount[1][c] > 1) score += 15 * (pawnCount[1][c] - 1);

        bool wIso = pawnCount[0][c] > 0
            && !((c > 0 && pawnCount[0][c - 1]) || (c < 7 && pawnCount[0][c + 1]));
        bool bIso = pawnCount[1][c] > 0
            && !((c > 0 && pawnCount[1][c - 1]) || (c < 7 && pawnCount[1][c + 1]));
        if (wIso) score -= 20 * pawnCount[0][c];
        if (bIso) score += 20 * pawnCount[1][c];
    }

    // King safety: pawn shield
    if (kingPos[0][0] >= 0) {
        int kr = kingPos[0][0], kc = kingPos[0][1];
        int shield = 0;
        for (int dc = -1; dc <= 1; dc++) {
            int col = kc + dc;
            if (col < 0 || col >= 8) continue;
            for (int dr = 1; dr <= 2; dr++) {
                int row = kr - dr;
                if (row < 0 || row >= 8) continue;
                const Piece* pp = board_at(board, row, col);
                if (pp && pp->color == PIECE_WHITE && pp->type == PAWN)
                    shield += 15;
            }
        }
        if (kr == 7 && (kc == 6 || kc == 2)) shield += 20;
        score += shield;
    }
    if (kingPos[1][0] >= 0) {
        int kr = kingPos[1][0], kc = kingPos[1][1];
        int shield = 0;
        for (int dc = -1; dc <= 1; dc++) {
            int col = kc + dc;
            if (col < 0 || col >= 8) continue;
            for (int dr = 1; dr <= 2; dr++) {
                int row = kr + dr;
                if (row < 0 || row >= 8) continue;
                const Piece* pp = board_at(board, row, col);
                if (pp && pp->color == PIECE_BLACK && pp->type == PAWN)
                    shield += 15;
            }
        }
        if (kr == 0 && (kc == 6 || kc == 2)) shield += 20;
        score -= shield;
    }

    // Passed pawns
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            const Piece* p = board_at(board, r, c);
            if (!p || p->type != PAWN) continue;
            bool passed = true;
            if (p->color == PIECE_WHITE) {
                for (int rr = r - 1; rr >= 0 && passed; rr--)
                    for (int cc = (c > 0 ? c - 1 : 0); cc <= (c < 7 ? c + 1 : 7); cc++)
                        if (board_at(board, rr, cc) && board_at(board, rr, cc)->type == PAWN
                            && board_at(board, rr, cc)->color == PIECE_BLACK)
                            { passed = false; break; }
                if (passed) score += 50;
            } else {
                for (int rr = r + 1; rr < 8 && passed; rr++)
                    for (int cc = (c > 0 ? c - 1 : 0); cc <= (c < 7 ? c + 1 : 7); cc++)
                        if (board_at(board, rr, cc) && board_at(board, rr, cc)->type == PAWN
                            && board_at(board, rr, cc)->color == PIECE_WHITE)
                            { passed = false; break; }
                if (passed) score -= 50;
            }
        }
    }

    // Rook on open / semi-open file
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            const Piece* p = board_at(board, r, c);
            if (!p || p->type != ROOK) continue;
            bool wp = false, bp = false;
            for (int rr = 0; rr < 8; rr++) {
                const Piece* pp = board_at(board, rr, c);
                if (pp && pp->type == PAWN) {
                    if (pp->color == PIECE_WHITE) wp = true;
                    else bp = true;
                }
            }
            int bonus = 0;
            if (!wp && !bp) bonus = 25;
            else if (!wp || !bp) bonus = 12;
            if (p->color == PIECE_WHITE) score += bonus;
            else score -= bonus;
        }
    }

    // Outpost bonus and piece adjustment by pawn structure
    int totalPawns = 0;
    for (int c = 0; c < 8; c++) totalPawns += pawnCount[0][c] + pawnCount[1][c];
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            const Piece* p = board_at(board, r, c);
            if (!p || (p->type != KNIGHT && p->type != BISHOP)) continue;
            int adj;
            if (totalPawns >= 12) adj = (p->type == KNIGHT) ? 10 : -10;
            else if (totalPawns <= 6) adj = (p->type == KNIGHT) ? -10 : 10;
            else adj = 0;
            bool protected = false, canBeAttacked = false;
            if (p->color == PIECE_WHITE) {
                if (r < 7) {
                    if (c > 0) { const Piece* pp = board_at(board, r+1, c-1); if (pp && pp->color == PIECE_WHITE && pp->type == PAWN) protected = true; }
                    if (c < 7) { const Piece* pp = board_at(board, r+1, c+1); if (pp && pp->color == PIECE_WHITE && pp->type == PAWN) protected = true; }
                }
                if (r > 0) {
                    if (c > 0) { const Piece* pp = board_at(board, r-1, c-1); if (pp && pp->color == PIECE_BLACK && pp->type == PAWN) canBeAttacked = true; }
                    if (c < 7) { const Piece* pp = board_at(board, r-1, c+1); if (pp && pp->color == PIECE_BLACK && pp->type == PAWN) canBeAttacked = true; }
                }
            } else {
                if (r > 0) {
                    if (c > 0) { const Piece* pp = board_at(board, r-1, c-1); if (pp && pp->color == PIECE_BLACK && pp->type == PAWN) protected = true; }
                    if (c < 7) { const Piece* pp = board_at(board, r-1, c+1); if (pp && pp->color == PIECE_BLACK && pp->type == PAWN) protected = true; }
                }
                if (r < 7) {
                    if (c > 0) { const Piece* pp = board_at(board, r+1, c-1); if (pp && pp->color == PIECE_WHITE && pp->type == PAWN) canBeAttacked = true; }
                    if (c < 7) { const Piece* pp = board_at(board, r+1, c+1); if (pp && pp->color == PIECE_WHITE && pp->type == PAWN) canBeAttacked = true; }
                }
            }
            int bonus = adj;
            if (protected && !canBeAttacked) bonus += (p->type == KNIGHT) ? 20 : 15;
            if (p->color == PIECE_WHITE) score += bonus; else score -= bonus;
        }
    }

    return score;
}

// ---------------------------------------------------------------------------
// Move generation
// ---------------------------------------------------------------------------
static int gen(Board* board, PieceColor color, ScoredMove* moves, int max) {
    int n = 0;
    for (int r = 0; r < 8 && n < max; r++) {
        for (int c = 0; c < 8 && n < max; c++) {
            const Piece* p = board_at(board, r, c);
            if (!p || p->color != color) continue;
            MoveList ml;
            board_get_legal_moves(board, r, c, &ml);
            for (int i = 0; i < ml.count && n < max; i++) {
                int tr = ml.moves[i][0], tc = ml.moves[i][1];
                const Piece* cap = board_at(board, tr, tc);
                int baseCapScore = cap ? (1000 + cap->type * 10 - p->type) : 0;
                if (p->type == PAWN && (tr == 0 || tr == 7)) {
                    static const int promos[] = {QUEEN, ROOK, BISHOP, KNIGHT};
                    for (int pi = 0; pi < 4 && n < max; pi++) {
                        moves[n].fromRow = r; moves[n].fromCol = c;
                        moves[n].toRow = tr; moves[n].toCol = tc;
                        moves[n].promoType = promos[pi];
                        moves[n].score = baseCapScore + 100 - pi * 30;
                        n++;
                    }
                } else {
                    moves[n].fromRow = r; moves[n].fromCol = c;
                    moves[n].toRow = tr; moves[n].toCol = tc;
                    moves[n].promoType = 0;
                    moves[n].score = baseCapScore;
                    n++;
                }
            }
        }
    }
    return n;
}

static int cmp(const void* a, const void* b) {
    return ((const ScoredMove*)b)->score - ((const ScoredMove*)a)->score;
}

// ---------------------------------------------------------------------------
// Quiescence search
// ---------------------------------------------------------------------------
static int qs(Board* board, int alpha, int beta, PieceColor us) {
    int stand = eval(board);
    if (us == PIECE_BLACK) stand = -stand;
    if (stand >= beta) return beta;
    if (stand > alpha) alpha = stand;

    ScoredMove m[128];
    int n = gen(board, us, m, 128), j = 0;
    for (int i = 0; i < n; i++) if (m[i].score > 0) m[j++] = m[i];
    n = j;
    qsort(m, n, sizeof(ScoredMove), cmp);

    for (int i = 0; i < n; i++) {
        if ((nodes++ & 4095) == 0 && (double)(clock() - startTime) / CLOCKS_PER_SEC > timeLimit)
            { abortSearch = 1; return alpha; }
        if (abortSearch) return alpha;

        board_make_move(board, m[i].fromRow, m[i].fromCol, m[i].toRow, m[i].toCol, m[i].promoType);
        if (!board_is_in_check(board, us)) {
            int s = -qs(board, -beta, -alpha, opponent(us));
            board_undo_move(board);
            if (s >= beta) return beta;
            if (s > alpha) alpha = s;
        } else board_undo_move(board);
    }
    return alpha;
}

// ---------------------------------------------------------------------------
// Full-width search
// ---------------------------------------------------------------------------
static int search(Board* board, int depth, int alpha, int beta, PieceColor us, int ply) {
    if (abortSearch) return 0;
    if ((++nodes & 8191) == 0 && (double)(clock() - startTime) / CLOCKS_PER_SEC > timeLimit)
        { abortSearch = 1; return 0; }

    U64 posHash = board->hash ^ (us == PIECE_BLACK ? sideKey : 0);

    // TT probe
    TTEntry* entry = NULL;
    bool ttHit = ttProbe(posHash, &entry);
    if (ttHit && entry->depth >= depth) {
        int sc = entry->score;
        if (sc > MATE - MAX_PLY) sc -= ply;
        else if (sc < -MATE + MAX_PLY) sc += ply;
        if (entry->flags == TT_EXACT) return sc;
        if (entry->flags == TT_BETA && sc >= beta) return beta;
        if (entry->flags == TT_ALPHA && sc <= alpha) return alpha;
    }

    int ttFr = -1, ttFc = -1, ttTr = -1, ttTc = -1, ttPromo = 0;
    if (ttHit && entry->move)
        unpackMove(entry->move, &ttFr, &ttFc, &ttTr, &ttTc, &ttPromo);

    bool inCheck = board_is_in_check(board, us);
    if (inCheck) depth++;
    if (depth <= 0) return qs(board, alpha, beta, us);

    // Static eval for pruning
    int staticEval = -INF;
    if (!inCheck) {
        staticEval = eval(board);
        if (us == PIECE_BLACK) staticEval = -staticEval;

        // Static null-move pruning
        if (depth >= 3 && staticEval >= beta) {
            int s = -search(board, depth - 1 - 3, -beta, -beta + 1, opponent(us), ply + 1);
            if (abortSearch) return 0;
            if (s >= beta) return beta;
        }
    }

    ScoredMove m[256];
    int n = gen(board, us, m, 256);
    if (n == 0) return inCheck ? -MATE + ply : 0;

    // Internal Iterative Deepening
    if (depth >= 3 && ttFr == -1 && !inCheck) {
        search(board, depth - 2, alpha, beta, us, ply);
        ttHit = ttProbe(posHash, &entry);
        if (ttHit && entry->move)
            unpackMove(entry->move, &ttFr, &ttFc, &ttTr, &ttTc, &ttPromo);
    }

    // Move ordering
    int usIdx = (us == PIECE_WHITE) ? 0 : 1;
    for (int i = 0; i < n; i++) {
        int fs = m[i].fromRow * 8 + m[i].fromCol;
        int ts = m[i].toRow * 8 + m[i].toCol;
        int p = fs * 64 + ts;
        if (ttFr == m[i].fromRow && ttFc == m[i].fromCol
            && ttTr == m[i].toRow && ttTc == m[i].toCol) {
            m[i].score = 2000000;
        } else if (m[i].score > 0) {
            m[i].score = m[i].score + 1000000;
        } else if (p == killers[0][ply]) {
            m[i].score = 900000;
        } else if (p == killers[1][ply]) {
            m[i].score = 800000;
        } else {
            m[i].score = history[usIdx][fs][ts];
        }
    }
    qsort(m, n, sizeof(ScoredMove), cmp);

    int bestScore = -INF;
    int bestFr = -1, bestFc = -1, bestTr = -1, bestTc = -1, bestPromo = 0;
    int oldAlpha = alpha;
    int searched = 0;

    for (int i = 0; i < n; i++) {
        // Futility pruning: skip quiet moves that can't reach alpha
        if (i > 0 && depth <= 3 && !inCheck && m[i].score < 1000000
            && staticEval + 120 * depth < alpha) {
            continue;
        }

        board_make_move(board, m[i].fromRow, m[i].fromCol, m[i].toRow, m[i].toCol, m[i].promoType);
        if (board_is_in_check(board, us)) { board_undo_move(board); continue; }
        searched++;
        int score;
        int fs = m[i].fromRow * 8 + m[i].fromCol;
        int ts = m[i].toRow * 8 + m[i].toCol;
        int packed = fs * 64 + ts;

        if (i == 0) {
            score = -search(board, depth - 1, -beta, -alpha,
                            opponent(us), ply + 1);
        } else {
            bool doLMR = searched > 3 && depth >= 3 && m[i].score < 1000000 && !inCheck;
            int R = doLMR ? 1 + (searched - 4) / 4 : 0;
            if (R > 2) R = 2;
            if (R > depth - 1) R = depth - 1;

            if (R > 0) {
                score = -search(board, depth - 1 - R, -alpha - 1, -alpha,
                                opponent(us), ply + 1);
                if (score > alpha)
                    score = -search(board, depth - 1, -alpha - 1, -alpha,
                                    opponent(us), ply + 1);
            } else {
                score = -search(board, depth - 1, -alpha - 1, -alpha,
                                opponent(us), ply + 1);
            }

            if (score > alpha)
                score = -search(board, depth - 1, -beta, -alpha,
                                opponent(us), ply + 1);
        }

        board_undo_move(board);
        if (abortSearch) return 0;

        if (score > bestScore) {
            bestScore = score;
            bestFr = m[i].fromRow; bestFc = m[i].fromCol;
            bestTr = m[i].toRow; bestTc = m[i].toCol;
            bestPromo = m[i].promoType;
        }
        if (score > alpha) {
            alpha = score;
            if (ply == 0) {
                pvMoveFrom = fs;
                pvMoveTo = ts;
            }
        }
        if (alpha >= beta) {
            int storeScore = bestScore;
            if (storeScore > MATE - MAX_PLY) storeScore += ply;
            else if (storeScore < -MATE + MAX_PLY) storeScore -= ply;
            ttStore(posHash, depth, storeScore, TT_BETA,
                    bestFr, bestFc, bestTr, bestTc, bestPromo);

            if (m[i].score < 1000000 && depth >= 1) {
                if (killers[0][ply] != packed) {
                    killers[1][ply] = killers[0][ply];
                    killers[0][ply] = packed;
                }
                history[usIdx][fs][ts] += depth * depth;
            }
            break;
        }
    }

    if (!abortSearch) {
        int flags = TT_EXACT;
        if (bestScore <= oldAlpha) flags = TT_ALPHA;
        else if (bestScore >= beta) flags = TT_BETA;
        int storeScore = bestScore;
        if (storeScore > MATE - MAX_PLY) storeScore += ply;
        else if (storeScore < -MATE + MAX_PLY) storeScore -= ply;
        ttStore(posHash, depth, storeScore, flags,
                bestFr, bestFc, bestTr, bestTc, bestPromo);
    }

    return bestScore;
}

// ---------------------------------------------------------------------------
// Engine API
// ---------------------------------------------------------------------------
void engine_init(void) {
    sideKey = board_get_side_key();
    ttInit();
    book_init();
    srand((unsigned)time(NULL));
}

void engine_cancel(void) { abortSearch = 1; }

void engine_best_move(Board* board, PieceColor color,
                      int* outFromRow, int* outFromCol,
                      int* outToRow, int* outToCol,
                      int* outPromoType) {
    nodes = 0; abortSearch = 0; startTime = clock();
    {
        int phase = 0;
        for (int r = 0; r < 8; r++)
            for (int c = 0; c < 8; c++) {
                const Piece* p = board_at(board, r, c);
                if (!p) continue;
                int t = p->type;
                if (t != PAWN && t != KING) {
                    int w = (t == KNIGHT || t == BISHOP) ? 1 : (t == ROOK) ? 2 : 4;
                    phase += w;
                }
            }
        if (phase > 24) phase = 24;
        timeLimit = 1.5 + (phase / 24.0) * 1.5;
    }
    memset(history, 0, sizeof(history));
    for (int i = 0; i < MAX_PLY; i++) { killers[0][i] = -1; killers[1][i] = -1; }
    pvMoveFrom = -1; pvMoveTo = -1;

    ScoredMove best = {0, 0, 0, 0, -INF, 0};
    ScoredMove root[256];
    int rootN = gen(board, color, root, 256);
    if (rootN == 0) { *outFromRow = *outFromCol = *outToRow = *outToCol = 0; return; }
    qsort(root, rootN, sizeof(ScoredMove), cmp);

    // Book probe with verification
    int bfr, bfc, btr, btc;
    if (book_probe(board, color, &bfr, &bfc, &btr, &btc)) {
        int savedNodes = nodes;
        bool savedAbort = abortSearch;
        nodes = 0; abortSearch = 0;

        Board copy;
        board_copy(&copy, board);
        board_make_move(&copy, bfr, bfc, btr, btc, 0);
        bool legal = !board_is_in_check(&copy, color);
        int bookScore = -INF;
        if (legal)
            bookScore = -search(&copy, 4, -INF, INF, opponent(color), 1);
        board_clear(&copy);

        nodes = savedNodes;
        abortSearch = savedAbort;

        if (legal && bookScore > -100) {
            *outFromRow = bfr; *outFromCol = bfc;
            *outToRow = btr; *outToCol = btc;
            return;
        }
    }

    // Score root moves: TT, then captures, then killers/history
    U64 rootHash = board->hash ^ (color == PIECE_BLACK ? sideKey : 0);
    TTEntry* rootEntry = NULL;
    if (ttProbe(rootHash, &rootEntry) && rootEntry->move) {
        int rfr, rfc, rtr, rtc, rpromo;
        unpackMove(rootEntry->move, &rfr, &rfc, &rtr, &rtc, &rpromo);
        for (int i = 0; i < rootN; i++) {
            if (root[i].fromRow == rfr && root[i].fromCol == rfc
                && root[i].toRow == rtr && root[i].toCol == rtc
                && root[i].promoType == rpromo) {
                root[i].score = 3000000;
                break;
            }
        }
    }

    int prevScore = -INF;

    for (int d = 1; d <= 30; d++) {
        if (d > 1) {
            for (int i = 0; i < rootN; i++) {
                int fs = root[i].fromRow * 8 + root[i].fromCol;
                int ts = root[i].toRow * 8 + root[i].toCol;
                if (fs == pvMoveFrom && ts == pvMoveTo) {
                    ScoredMove tmp = root[0]; root[0] = root[i]; root[i] = tmp;
                    break;
                }
            }
        }

        int alpha = -INF, beta = INF;
        if (d >= 3 && prevScore > -MATE + MAX_PLY && prevScore < MATE - MAX_PLY) {
            alpha = prevScore - 25;
            beta = prevScore + 25;
        }

        for (;;) {
            ScoredMove bestD = {0, 0, 0, 0, -INF, 0};
            int currentAlpha = alpha;
            int currentBeta = beta;

            for (int i = 0; i < rootN; i++) {
                board_make_move(board, root[i].fromRow, root[i].fromCol,
                                root[i].toRow, root[i].toCol, root[i].promoType);
                if (board_is_in_check(board, color)) { board_undo_move(board); continue; }
                int s;
                if (i == 0) {
                    s = -search(board, d - 1, -currentBeta, -currentAlpha,
                                opponent(color), 1);
                } else {
                    s = -search(board, d - 1, -currentAlpha - 1, -currentAlpha,
                                opponent(color), 1);
                    if (s > currentAlpha)
                        s = -search(board, d - 1, -currentBeta, -currentAlpha,
                                    opponent(color), 1);
                }
                board_undo_move(board);
                if (abortSearch) break;
                if (s > bestD.score) { bestD = root[i]; bestD.score = s; }
                if (s > currentAlpha) currentAlpha = s;
            }

            if (abortSearch) break;

            // Aspiration recovery — widen window and re-search
            if (beta != INF && bestD.score >= beta) {
                beta = INF;
                continue;
            }
            if (alpha != -INF && bestD.score <= alpha) {
                alpha = -INF;
                beta = INF;
                continue;
            }

            best = bestD;
            prevScore = bestD.score;
            break;
        }

        if (abortSearch) break;
        if (best.score > MATE - 500 || best.score < -MATE + 500) break;
    }

    *outFromRow = best.fromRow; *outFromCol = best.fromCol;
    *outToRow = best.toRow; *outToCol = best.toCol;
    *outPromoType = best.promoType;
}
