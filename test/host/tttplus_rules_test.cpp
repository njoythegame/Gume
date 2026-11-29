// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: Copyright (C) 2026 iamankushpandit <https://github.com/iamankushpandit>
//
// Part of Braino! -- https://github.com/iamankushpandit/Gume
// Free software under GPL-3.0-or-later. Reusing any part of this file, in
// any work, must keep this notice, credit iamankushpandit as the
// author, and stay under the same licence with corresponding source
// offered. See LICENSE and NOTICE.md.

// Host-side test of the Tic-Tac-Toe Plus rules and computer player, compiled
// against the real src/games/TttPlusRules.cpp. The rules are pure C++ with no
// Arduino in them; this file is what proves it, since it will not compile
// otherwise. Run by CI (tools/run_host_tests.py); build it by hand with any host C++17 compiler:
//
//   g++ -std=c++17 -O2 -Wall -Wextra -I src/games test/host/tttplus_rules_test.cpp src/games/TttPlusRules.cpp -o tttplus_test && ./tttplus_test
//
// What it checks: Infinite's removal rule (the fourth mark takes the oldest
// off, before the line is checked, and the vacated cell may be taken again);
// Cover-up's size rule, hands, a cover breaking a line and the no-move draw;
// Memory's sequences (no repeats in a row, levels are prefixes); then plays
// thousands of seeded games computer against computer at both strengths,
// checking invariants after every move, and that the hard computer never
// loses Cover-up to the easy one more often than it wins.
#include "TttPlusRules.h"

#include <chrono>
#include <cstdio>

using namespace Ttp;

static int failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static void infiniteRules() {
    Infinite s;
    reset(s);
    CHECK(s.turn == X);
    CHECK(leavingNext(s, X) == NO_CELL);
    // X: 0, 1, 5   O: 3, 4, 8  -- nobody in line yet.
    const uint8_t moves[] = {0, 3, 1, 4, 5, 8};
    for (uint8_t m : moves) CHECK(play(s, m));
    CHECK(s.winner == EMPTY);
    CHECK(s.count[X] == 3 && s.count[O] == 3);
    CHECK(leavingNext(s, X) == 0);
    CHECK(leavingNext(s, O) == 3);
    // An occupied cell that is not the mover's oldest is refused, unchanged.
    Infinite before = s;
    CHECK(!play(s, 4));
    CHECK(s.cell[4] == before.cell[4] && s.turn == before.turn);
    // X places 2: its 0 leaves first, so 0-1-2 is NOT a line (0 is gone).
    CHECK(play(s, 2));
    CHECK(s.cell[0] == EMPTY);
    CHECK(s.winner == EMPTY);
    CHECK(s.count[X] == 3);
    CHECK(leavingNext(s, X) == 1);
    // O may place on its own oldest cell (3): it leaves, then comes back.
    CHECK(legal(s, 3));
    CHECK(play(s, 3));
    CHECK(s.cell[3] == O && s.count[O] == 3 && leavingNext(s, O) == 4);
    // A real win: X has 1, 5, 2. X plays 7 -> 1 leaves -> X: 5, 2, 7. No line.
    CHECK(play(s, 7));
    CHECK(s.winner == EMPTY);
    // O: 4, 8, 3. O plays 5? occupied by X. O plays 0 -> 4 leaves -> 8,3,0: no.
    CHECK(play(s, 0));
    CHECK(s.winner == EMPTY);
    // Construct a straight win from fresh.
    reset(s);
    const uint8_t win[] = {0, 3, 1, 4, 2};
    for (uint8_t m : win) CHECK(play(s, m));
    CHECK(s.winner == X);
    CHECK(s.line == 0);
    CHECK(!play(s, 8));  // the game is over
}

static void coverRules() {
    CoverUp s;
    reset(s);
    CHECK(s.hand[X][1] == 2 && s.hand[O][3] == 2);
    CHECK(play(s, 4, 2));          // X medium centre
    CHECK(!legal(s, 4, 1));        // O small cannot cover medium
    CHECK(!legal(s, 4, 2));        // nor an equal size
    CHECK(legal(s, 4, 3));
    CHECK(play(s, 4, 3));          // O large covers it
    CHECK(top(s, 4).side == O && top(s, 4).size == 3);
    CHECK(s.depth[4] == 2);
    CHECK(s.hand[X][2] == 1 && s.hand[O][3] == 1);
    CHECK(!legal(s, 4, 3));        // nothing covers a large piece

    // Hands run out: X uses both smalls, then a third is refused.
    reset(s);
    CHECK(play(s, 0, 1));  // X
    CHECK(play(s, 8, 1));  // O
    CHECK(play(s, 1, 1));  // X
    CHECK(play(s, 7, 1));  // O
    CHECK(!legal(s, 2, 1));
    CHECK(s.hand[X][1] == 0);

    // A cover breaks a line in the making, and a line of tops wins.
    reset(s);
    CHECK(play(s, 0, 1));  // X
    CHECK(play(s, 8, 1));  // O
    CHECK(play(s, 1, 1));  // X threatens 2
    CHECK(play(s, 1, 3));  // O covers X's 1 with a large
    CHECK(top(s, 1).side == O);
    CHECK(play(s, 2, 2));  // X 0 and 2, but 1 is O's: no line
    CHECK(s.winner == EMPTY);
    CHECK(play(s, 4, 3));  // O: 8, 4, 1 not a line; O has 1(L) 4(L) 8(s)
    CHECK(play(s, 6, 2));  // X
    CHECK(play(s, 7, 2));  // O 1-4-7 column: O wins
    CHECK(s.winner == O);
    CHECK(s.line == 4);

    // No legal move is a draw, recognised the moment the turn passes.
    reset(s);
    s.hand[O][1] = s.hand[O][2] = s.hand[O][3] = 0;
    CHECK(play(s, 0, 1));
    CHECK(s.drawn);
    CHECK(over(s));
}

static void memoryRules() {
    for (uint32_t seed = 1; seed < 2000; ++seed) {
        uint8_t prev = NO_CELL;
        for (uint8_t i = 0; i < MAX_LENGTH; ++i) {
            const uint8_t c = memoryCell(seed, i);
            CHECK(c < CELLS);
            CHECK(c != prev);
            prev = c;
        }
    }
    CHECK(memoryLength(1) == START_LENGTH);
    CHECK(memoryLength(LEVELS) == MAX_LENGTH);
}

static void selfPlayInfinite() {
    unsigned xWins = 0, oWins = 0, unfinished = 0;
    for (uint32_t game = 0; game < 1500; ++game) {
        Infinite s;
        reset(s);
        const Level lx = game % 3 == 0 ? Level::Hard : Level::Easy;
        const Level lo = game % 2 == 0 ? Level::Hard : Level::Easy;
        for (uint16_t ply = 0; ply < 200 && s.winner == EMPTY; ++ply) {
            const uint8_t mover = s.turn;
            const uint8_t c = chooseInfinite(s, mover == X ? lx : lo, game * 977u + ply);
            CHECK(c != NO_CELL);
            CHECK(legal(s, c));
            CHECK(play(s, c));
            CHECK(s.count[X] <= INFINITE_KEEP && s.count[O] <= INFINITE_KEEP);
            uint8_t onBoard[3] = {0, 0, 0};
            for (uint8_t k = 0; k < CELLS; ++k) ++onBoard[s.cell[k]];
            CHECK(onBoard[X] == s.count[X] && onBoard[O] == s.count[O]);
            for (uint8_t side = X; side <= O; ++side) {
                for (uint8_t k = 0; k < s.count[side]; ++k) {
                    CHECK(s.cell[s.queue[side][k]] == side);
                }
            }
        }
        if (s.winner == X) ++xWins;
        else if (s.winner == O) ++oWins;
        else ++unfinished;
    }
    std::printf("infinite: X %u  O %u  unfinished %u\n", xWins, oWins, unfinished);
    CHECK(xWins + oWins > 0);

    // Hard against Easy, sides alternating: the strengths must be different.
    unsigned hardWins = 0, easyWins = 0;
    for (uint32_t game = 0; game < 600; ++game) {
        Infinite s;
        reset(s);
        const uint8_t hardSide = game % 2 ? X : O;
        for (uint16_t ply = 0; ply < 200 && s.winner == EMPTY; ++ply) {
            const Level level = s.turn == hardSide ? Level::Hard : Level::Easy;
            CHECK(play(s, chooseInfinite(s, level, game * 31u + ply)));
        }
        if (s.winner == hardSide) ++hardWins;
        else if (s.winner != EMPTY) ++easyWins;
    }
    std::printf("infinite hard vs easy: hard %u  easy %u\n", hardWins, easyWins);
    CHECK(hardWins > 4 * easyWins);
}

static void selfPlayCover() {
    unsigned hardWins = 0, easyWins = 0, draws = 0;
    for (uint32_t game = 0; game < 1500; ++game) {
        CoverUp s;
        reset(s);
        const uint8_t hardSide = game % 2 == 0 ? X : O;
        while (!over(s)) {
            const Level level = s.turn == hardSide ? Level::Hard : Level::Easy;
            const CoverMove m = chooseCoverUp(s, level, game * 131u + s.moves);
            CHECK(m.cell != NO_CELL);
            CHECK(legal(s, m.cell, m.size));
            CHECK(play(s, m.cell, m.size));
            CHECK(s.moves <= 12);
            for (uint8_t c = 0; c < CELLS; ++c) {
                for (uint8_t k = 1; k < s.depth[c]; ++k) {
                    CHECK(s.stack[c][k].size > s.stack[c][k - 1].size);
                }
            }
        }
        if (s.winner == hardSide) ++hardWins;
        else if (s.winner != EMPTY) ++easyWins;
        else ++draws;
    }
    std::printf("cover-up: hard %u  easy %u  draws %u\n", hardWins, easyWins, draws);
    CHECK(hardWins > easyWins);
}

/* A frame is 20ms on the device and the device is far slower than this host,
 * so the worst single decision here must be well under a millisecond-scale
 * budget. Measured, not assumed: this prints the worst case seen. */
static void decisionCost() {
    using clock = std::chrono::steady_clock;
    double worst = 0;
    for (uint32_t game = 0; game < 200; ++game) {
        CoverUp c;
        reset(c);
        Infinite i;
        reset(i);
        for (uint8_t ply = 0; ply < 12 && !over(c); ++ply) {
            const auto t0 = clock::now();
            const CoverMove m = chooseCoverUp(c, Level::Hard, game + ply);
            const double us = std::chrono::duration<double, std::micro>(clock::now() - t0).count();
            if (us > worst) worst = us;
            play(c, m.cell, m.size);
        }
        for (uint8_t ply = 0; ply < 30 && i.winner == EMPTY; ++ply) {
            const auto t0 = clock::now();
            const uint8_t m = chooseInfinite(i, Level::Hard, game + ply);
            const double us = std::chrono::duration<double, std::micro>(clock::now() - t0).count();
            if (us > worst) worst = us;
            play(i, m);
        }
    }
    std::printf("worst hard decision on this host: %.0f us\n", worst);
}

int main() {
    infiniteRules();
    coverRules();
    memoryRules();
    selfPlayInfinite();
    selfPlayCover();
    decisionCost();
    if (failures) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    std::printf("tttplus rules: all passed\n");
    return 0;
}
