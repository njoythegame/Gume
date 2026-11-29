// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: Copyright (C) 2026 iamankushpandit <https://github.com/iamankushpandit>
//
// Part of Braino! -- https://github.com/iamankushpandit/Gume
// Free software under GPL-3.0-or-later. Reusing any part of this file, in
// any work, must keep this notice, credit iamankushpandit as the
// author, and stay under the same licence with corresponding source
// offered. See LICENSE and NOTICE.md.

#include "TttPlusRules.h"

namespace Ttp {

const uint8_t LINES[8][3] = {
    {0, 1, 2}, {3, 4, 5}, {6, 7, 8},
    {0, 3, 6}, {1, 4, 7}, {2, 5, 8},
    {0, 4, 8}, {2, 4, 6},
};

int8_t findLine(const uint8_t owner[CELLS]) {
    for (int8_t i = 0; i < 8; ++i) {
        const uint8_t a = owner[LINES[i][0]];
        if (a != EMPTY && a == owner[LINES[i][1]] && a == owner[LINES[i][2]]) {
            return i;
        }
    }
    return -1;
}

uint32_t mix(uint32_t seed, uint32_t salt) {
    uint32_t h = seed ^ (salt * 0x9E3779B9u);
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

// ---------------------------------------------------------------------------
// Infinite
// ---------------------------------------------------------------------------

void reset(Infinite& s) {
    for (uint8_t c = 0; c < CELLS; ++c) {
        s.cell[c] = EMPTY;
    }
    for (uint8_t side = 0; side < 3; ++side) {
        s.count[side] = 0;
        for (uint8_t k = 0; k < INFINITE_KEEP; ++k) {
            s.queue[side][k] = NO_CELL;
        }
    }
    s.turn = X;
    s.winner = EMPTY;
    s.line = -1;
    s.moves = 0;
}

uint8_t leavingNext(const Infinite& s, uint8_t side) {
    if (side != X && side != O) {
        return NO_CELL;
    }
    return s.count[side] >= INFINITE_KEEP ? s.queue[side][0] : NO_CELL;
}

bool legal(const Infinite& s, uint8_t cell) {
    if (s.winner != EMPTY || cell >= CELLS) {
        return false;
    }
    if (s.cell[cell] == EMPTY) {
        return true;
    }
    /* The mover's own oldest mark leaves first, so its cell is free. */
    return cell == leavingNext(s, s.turn);
}

bool play(Infinite& s, uint8_t cell) {
    if (!legal(s, cell)) {
        return false;
    }
    const uint8_t side = s.turn;
    if (s.count[side] >= INFINITE_KEEP) {
        s.cell[s.queue[side][0]] = EMPTY;
        for (uint8_t k = 0; k + 1 < INFINITE_KEEP; ++k) {
            s.queue[side][k] = s.queue[side][k + 1];
        }
        s.queue[side][INFINITE_KEEP - 1] = NO_CELL;
        --s.count[side];
    }
    s.cell[cell] = side;
    s.queue[side][s.count[side]] = cell;
    ++s.count[side];
    ++s.moves;
    s.line = findLine(s.cell);
    if (s.line >= 0) {
        s.winner = side;
    } else {
        s.turn = other(side);
    }
    return true;
}

// ---------------------------------------------------------------------------
// Cover-up
// ---------------------------------------------------------------------------

void reset(CoverUp& s) {
    for (uint8_t c = 0; c < CELLS; ++c) {
        s.depth[c] = 0;
        for (uint8_t k = 0; k < STACK; ++k) {
            s.stack[c][k] = Piece{EMPTY, 0};
        }
    }
    for (uint8_t side = 0; side < 3; ++side) {
        for (uint8_t size = 0; size <= SIZES; ++size) {
            s.hand[side][size] = (side == EMPTY || size == 0) ? 0 : PER_SIZE;
        }
    }
    s.turn = X;
    s.winner = EMPTY;
    s.drawn = false;
    s.line = -1;
    s.moves = 0;
}

Piece top(const CoverUp& s, uint8_t cell) {
    if (cell >= CELLS || s.depth[cell] == 0) {
        return Piece{EMPTY, 0};
    }
    return s.stack[cell][s.depth[cell] - 1];
}

static bool placeable(const CoverUp& s, uint8_t side, uint8_t cell, uint8_t size) {
    if (cell >= CELLS || size < 1 || size > SIZES) {
        return false;
    }
    if (s.hand[side][size] == 0) {
        return false;
    }
    return top(s, cell).size < size;
}

bool legal(const CoverUp& s, uint8_t cell, uint8_t size) {
    return !over(s) && placeable(s, s.turn, cell, size);
}

bool canMove(const CoverUp& s, uint8_t side) {
    for (uint8_t size = 1; size <= SIZES; ++size) {
        for (uint8_t c = 0; c < CELLS; ++c) {
            if (placeable(s, side, c, size)) {
                return true;
            }
        }
    }
    return false;
}

static void tops(const CoverUp& s, uint8_t owner[CELLS]) {
    for (uint8_t c = 0; c < CELLS; ++c) {
        owner[c] = top(s, c).side;
    }
}

bool play(CoverUp& s, uint8_t cell, uint8_t size) {
    if (!legal(s, cell, size)) {
        return false;
    }
    const uint8_t side = s.turn;
    s.stack[cell][s.depth[cell]] = Piece{side, size};
    ++s.depth[cell];
    --s.hand[side][size];
    ++s.moves;

    uint8_t owner[CELLS];
    tops(s, owner);
    /* Covering can complete the opponent's line as well as one's own only if
     * the covered piece was theirs and now isn't -- so a cover can BREAK their
     * line but never make it. One line is all there can be. */
    s.line = findLine(owner);
    if (s.line >= 0) {
        s.winner = owner[LINES[s.line][0]];
        return true;
    }
    s.turn = other(side);
    if (!canMove(s, s.turn)) {
        s.drawn = true;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Memory
// ---------------------------------------------------------------------------

uint8_t memoryCell(uint32_t seed, uint8_t index) {
    uint8_t prev = NO_CELL;
    uint8_t cell = 0;
    for (uint8_t i = 0; i <= index; ++i) {
        /* Eight choices once the previous cell is excluded: pick one of them,
         * then step over the previous cell. */
        const uint8_t span = prev == NO_CELL ? CELLS : CELLS - 1;
        cell = static_cast<uint8_t>(mix(seed, 0x100u + i) % span);
        if (prev != NO_CELL && cell >= prev) {
            ++cell;
        }
        prev = cell;
    }
    return cell;
}

// ---------------------------------------------------------------------------
// The computer: Infinite
// ---------------------------------------------------------------------------

namespace {

constexpr int16_t WIN = 1000;

/* Negamax from the mover's side. No draw exists in Infinite, so a search cut
 * off by depth scores the position by open lines. */
int16_t heuristic(const Infinite& s, uint8_t side) {
    int16_t score = 0;
    for (const auto& line : LINES) {
        uint8_t mine = 0;
        uint8_t theirs = 0;
        for (uint8_t k = 0; k < 3; ++k) {
            const uint8_t o = s.cell[line[k]];
            mine += o == side;
            theirs += o == other(side);
        }
        if (theirs == 0) score += mine * mine;
        if (mine == 0) score -= theirs * theirs;
    }
    return score;
}

int16_t negamax(const Infinite& s, uint8_t depth, int16_t alpha, int16_t beta) {
    if (s.winner != EMPTY) {
        /* The side that just moved won; the side to move lost. Sooner is
         * worse, so a long loss is preferred to a quick one. */
        return static_cast<int16_t>(-WIN - depth);
    }
    if (depth == 0) {
        return heuristic(s, s.turn);
    }
    int16_t best = -32000;
    for (uint8_t c = 0; c < CELLS; ++c) {
        if (!legal(s, c)) continue;
        Infinite next = s;
        play(next, c);
        const int16_t v = next.winner != EMPTY
                              ? static_cast<int16_t>(WIN + depth)
                              : static_cast<int16_t>(-negamax(next, depth - 1, -beta, -alpha));
        if (v > best) best = v;
        if (v > alpha) alpha = v;
        if (alpha >= beta) break;
    }
    return best;
}

/* A cell whose placement wins at once for `side`, or NO_CELL. Respects the
 * removal rule, by playing the move rather than looking at the board. */
uint8_t winningCell(const Infinite& s, uint8_t side) {
    Infinite probe = s;
    probe.turn = side;
    for (uint8_t c = 0; c < CELLS; ++c) {
        if (!legal(probe, c)) continue;
        Infinite next = probe;
        play(next, c);
        if (next.winner == side) return c;
    }
    return NO_CELL;
}

uint8_t randomLegal(const Infinite& s, uint32_t seed) {
    uint8_t options[CELLS];
    uint8_t n = 0;
    for (uint8_t c = 0; c < CELLS; ++c) {
        if (legal(s, c)) options[n++] = c;
    }
    return n == 0 ? NO_CELL : options[mix(seed, 7) % n];
}

}  // namespace

uint8_t chooseInfinite(const Infinite& s, Level level, uint32_t seed) {
    if (s.winner != EMPTY) {
        return NO_CELL;
    }
    const uint8_t win = winningCell(s, s.turn);
    if (win != NO_CELL) {
        return win;
    }
    const uint8_t threat = winningCell(s, other(s.turn));
    if (level == Level::Easy) {
        /* Blocks three times in four, and otherwise plays anywhere: enough
         * that a young player must make a real line, not enough that one
         * never can. */
        if (threat != NO_CELL && legal(s, threat) && mix(seed, 3) % 4 != 0) {
            return threat;
        }
        return randomLegal(s, seed);
    }
    int16_t best = -32000;
    uint8_t bestCell = NO_CELL;
    uint8_t ties = 0;
    for (uint8_t c = 0; c < CELLS; ++c) {
        if (!legal(s, c)) continue;
        Infinite next = s;
        play(next, c);
        const int16_t v = next.winner != EMPTY ? WIN
                                               : static_cast<int16_t>(-negamax(next, 3, -32000, 32000));
        if (v > best) {
            best = v;
            bestCell = c;
            ties = 1;
        } else if (v == best) {
            /* Reservoir pick among equals, so the hard computer does not open
             * the same way every game. */
            ++ties;
            if (mix(seed, 0x40u + c) % ties == 0) bestCell = c;
        }
    }
    return bestCell;
}

// ---------------------------------------------------------------------------
// The computer: Cover-up
// ---------------------------------------------------------------------------

namespace {

int16_t coverHeuristic(const CoverUp& s, uint8_t side) {
    int16_t score = 0;
    for (const auto& line : LINES) {
        uint8_t mine = 0;
        uint8_t theirs = 0;
        uint8_t safe = 0;
        for (uint8_t k = 0; k < 3; ++k) {
            const Piece p = top(s, line[k]);
            mine += p.side == side;
            theirs += p.side == other(side);
            safe += p.side == side && p.size == SIZES;
        }
        if (theirs == 0) score += mine * mine + safe;
        if (mine == 0) score -= theirs * theirs;
    }
    /* Big pieces in hand are what lets a player cover later. */
    score += s.hand[side][SIZES] - s.hand[other(side)][SIZES];
    return score;
}

int16_t coverNegamax(const CoverUp& s, uint8_t depth, int16_t alpha, int16_t beta) {
    if (s.winner != EMPTY) {
        return s.winner == s.turn ? static_cast<int16_t>(WIN + depth)
                                  : static_cast<int16_t>(-WIN - depth);
    }
    if (s.drawn) {
        return 0;
    }
    if (depth == 0) {
        return coverHeuristic(s, s.turn);
    }
    int16_t best = -32000;
    for (uint8_t size = SIZES; size >= 1; --size) {
        for (uint8_t c = 0; c < CELLS; ++c) {
            if (!legal(s, c, size)) continue;
            CoverUp next = s;
            play(next, c, size);
            int16_t v;
            if (next.winner != EMPTY) {
                v = next.winner == s.turn ? static_cast<int16_t>(WIN + depth)
                                          : static_cast<int16_t>(-WIN - depth);
            } else if (next.drawn) {
                v = 0;
            } else {
                v = static_cast<int16_t>(-coverNegamax(next, depth - 1, -beta, -alpha));
            }
            if (v > best) best = v;
            if (v > alpha) alpha = v;
            if (alpha >= beta) return best;
        }
    }
    return best;
}

CoverMove findCoverWin(const CoverUp& s, uint8_t side) {
    CoverUp probe = s;
    probe.turn = side;
    for (uint8_t size = 1; size <= SIZES; ++size) {
        for (uint8_t c = 0; c < CELLS; ++c) {
            if (!legal(probe, c, size)) continue;
            CoverUp next = probe;
            play(next, c, size);
            if (next.winner == side) return CoverMove{c, size};
        }
    }
    return CoverMove{NO_CELL, 0};
}

}  // namespace

CoverMove chooseCoverUp(const CoverUp& s, Level level, uint32_t seed) {
    if (over(s)) {
        return CoverMove{NO_CELL, 0};
    }
    const CoverMove win = findCoverWin(s, s.turn);
    if (win.cell != NO_CELL) {
        return win;
    }
    if (level == Level::Easy) {
        /* Block by covering or taking the opponent's winning cell, with the
         * smallest piece that does it, three times in four. */
        const CoverMove threat = findCoverWin(s, other(s.turn));
        if (threat.cell != NO_CELL && mix(seed, 5) % 4 != 0) {
            const uint8_t need = top(s, threat.cell).size;
            for (uint8_t size = static_cast<uint8_t>(need + 1); size <= SIZES; ++size) {
                if (legal(s, threat.cell, size)) {
                    /* Does putting it there actually stop the line? Playing
                     * it is the only honest test. */
                    CoverUp next = s;
                    play(next, threat.cell, size);
                    if (findCoverWin(next, other(s.turn)).cell == NO_CELL ||
                        next.winner == s.turn) {
                        return CoverMove{threat.cell, size};
                    }
                }
            }
        }
        CoverMove options[CELLS * SIZES];
        uint8_t n = 0;
        for (uint8_t size = 1; size <= SIZES; ++size) {
            for (uint8_t c = 0; c < CELLS; ++c) {
                if (legal(s, c, size)) options[n++] = CoverMove{c, size};
            }
        }
        return n == 0 ? CoverMove{NO_CELL, 0} : options[mix(seed, 9) % n];
    }
    int16_t best = -32000;
    CoverMove bestMove{NO_CELL, 0};
    uint8_t ties = 0;
    for (uint8_t size = 1; size <= SIZES; ++size) {
        for (uint8_t c = 0; c < CELLS; ++c) {
            if (!legal(s, c, size)) continue;
            CoverUp next = s;
            play(next, c, size);
            int16_t v;
            if (next.winner != EMPTY) {
                v = next.winner == s.turn ? WIN : static_cast<int16_t>(-WIN);
            } else if (next.drawn) {
                v = 0;
            } else {
                v = static_cast<int16_t>(-coverNegamax(next, 2, -32000, 32000));
            }
            if (v > best) {
                best = v;
                bestMove = CoverMove{c, size};
                ties = 1;
            } else if (v == best) {
                ++ties;
                if (mix(seed, 0x80u + size * CELLS + c) % ties == 0) {
                    bestMove = CoverMove{c, size};
                }
            }
        }
    }
    return bestMove;
}

}  // namespace Ttp
