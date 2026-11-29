// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: Copyright (C) 2026 iamankushpandit <https://github.com/iamankushpandit>
//
// Part of Braino! -- https://github.com/iamankushpandit/Gume
// Free software under GPL-3.0-or-later. Reusing any part of this file, in
// any work, must keep this notice, credit iamankushpandit as the
// author, and stay under the same licence with corresponding source
// offered. See LICENSE and NOTICE.md.

#pragma once

/* The rules of Tic-Tac-Toe Plus, as played. Pure C++: <stdint.h> and nothing
 * else, no Arduino, no drawing, no clock and no random source -- every
 * function is a function of its arguments and a seed. test/host/
 * tttplus_rules_test.cpp compiles this file with a host g++, which is what
 * proves it; a comment claiming purity is not a mechanism.
 *
 * Three games on one 3x3 grid. Cells are numbered 0..8, row by row.
 *
 * INFINITE. X and O take turns, and each may have at most three marks on the
 * board. Placing a fourth takes that player's OLDEST mark off first, and only
 * then is the line checked, so the mark that left cannot be part of a win.
 * The cell being placed on must be empty after the removal -- which means a
 * player may put the new mark exactly where their oldest one was. A board can
 * never fill, so there is no draw; a game that goes on too long is ended by
 * the players, not the rules.
 *
 * COVER-UP. Each player holds six pieces, two of each size 1 (small) to 3
 * (large). A piece goes on an empty cell or over a SMALLER piece of either
 * colour; it never moves again once placed. Only the top piece of a cell
 * counts for a line. A player with no legal placement on their turn ends the
 * game as a draw -- the board may still have no line on it, and nothing more
 * can change it that this player could choose.
 *
 * MEMORY. A sequence of cells lights up; the player repeats it. Level k
 * (1..LEVELS) is START_LENGTH + k - 1 cells long. Cell i of the sequence is
 * memoryCell(seed, i): a pure function, never two of the same cell in a row,
 * and level k's sequence is a prefix of level k+1's with the same seed, so a
 * run of levels grows one cell at a time as players expect. */

#include <stdint.h>

namespace Ttp {

constexpr uint8_t CELLS = 9;
constexpr uint8_t EMPTY = 0;
constexpr uint8_t X = 1;
constexpr uint8_t O = 2;
constexpr uint8_t NO_CELL = 0xFF;

constexpr uint8_t other(uint8_t side) { return side == X ? O : X; }

/* Every winning line, so the drawing code can strike through one. */
extern const uint8_t LINES[8][3];

/* The line a board's tops make, as an index into LINES, or -1. `owner(c)`
 * is whose mark is visible on cell c. */
int8_t findLine(const uint8_t owner[CELLS]);

// ---------------------------------------------------------------------------
// Infinite
// ---------------------------------------------------------------------------

constexpr uint8_t INFINITE_KEEP = 3;

struct Infinite {
    uint8_t cell[CELLS];             // EMPTY, X or O
    uint8_t queue[3][INFINITE_KEEP]; // [side][oldest..newest], NO_CELL if unused
    uint8_t count[3];                // marks on the board per side
    uint8_t turn;                    // whose move
    uint8_t winner;                  // EMPTY while play goes on
    int8_t line;                     // index into LINES once won, else -1
    uint16_t moves;                  // placements made, both sides
};

void reset(Infinite& s);
/* The cell that will leave on `side`'s next move, or NO_CELL if it has fewer
 * than three marks down. This is the mark the screen draws faded. */
uint8_t leavingNext(const Infinite& s, uint8_t side);
bool legal(const Infinite& s, uint8_t cell);
/* Plays `cell` for the side to move. Refuses an illegal move and changes
 * nothing. */
bool play(Infinite& s, uint8_t cell);

// ---------------------------------------------------------------------------
// Cover-up
// ---------------------------------------------------------------------------

constexpr uint8_t SIZES = 3;         // sizes 1..3
constexpr uint8_t PER_SIZE = 2;      // pieces of each size per side
constexpr uint8_t STACK = 3;         // at most one piece of each size per cell

struct Piece {
    uint8_t side;   // EMPTY for none
    uint8_t size;   // 1..3, 0 for none
};

struct CoverUp {
    Piece stack[CELLS][STACK];       // bottom..top; top is stack[c][depth[c]-1]
    uint8_t depth[CELLS];
    uint8_t hand[3][SIZES + 1];      // [side][size] pieces left to place
    uint8_t turn;
    uint8_t winner;                  // EMPTY while play goes on
    bool drawn;                      // ended with no legal placement
    int8_t line;
    uint16_t moves;
};

void reset(CoverUp& s);
Piece top(const CoverUp& s, uint8_t cell);
bool legal(const CoverUp& s, uint8_t cell, uint8_t size);
/* Any legal placement for `side` at all. */
bool canMove(const CoverUp& s, uint8_t side);
bool play(CoverUp& s, uint8_t cell, uint8_t size);
inline bool over(const CoverUp& s) { return s.winner != EMPTY || s.drawn; }

// ---------------------------------------------------------------------------
// Memory
// ---------------------------------------------------------------------------

constexpr uint8_t LEVELS = 9;
constexpr uint8_t START_LENGTH = 3;
constexpr uint8_t MAX_LENGTH = START_LENGTH + LEVELS - 1;

inline uint8_t memoryLength(uint8_t level) {
    return static_cast<uint8_t>(START_LENGTH + level - 1);
}
uint8_t memoryCell(uint32_t seed, uint8_t index);

// ---------------------------------------------------------------------------
// The computer
// ---------------------------------------------------------------------------

/* Two strengths. EASY takes a win when it has one, blocks a line most of the
 * time and otherwise plays loosely -- a computer that beats a young player
 * every time is a worse product than one they beat half the time. HARD
 * searches. Both are deterministic in (position, seed), so a bad move can be
 * reported and reproduced rather than described. */
enum class Level : uint8_t { Easy, Hard };

uint8_t chooseInfinite(const Infinite& s, Level level, uint32_t seed);

struct CoverMove {
    uint8_t cell;
    uint8_t size;
};
CoverMove chooseCoverUp(const CoverUp& s, Level level, uint32_t seed);

/* A small integer hash: the one source of every "random" choice above. */
uint32_t mix(uint32_t seed, uint32_t salt);

}  // namespace Ttp
