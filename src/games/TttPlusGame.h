// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: Copyright (C) 2026 iamankushpandit <https://github.com/iamankushpandit>
//
// Part of Braino! -- https://github.com/iamankushpandit/Gume
// Free software under GPL-3.0-or-later. Reusing any part of this file, in
// any work, must keep this notice, credit iamankushpandit as the
// author, and stay under the same licence with corresponding source
// offered. See LICENSE and NOTICE.md.

#pragma once

#include "engine/Game.h"
#include "games/TttPlusRules.h"
#include "ui/Ui.h"

struct AppMetadata;

const AppMetadata& tttPlusAppMetadata();

/* Tic-Tac-Toe Plus: three games on one 3x3 grid -- Infinite (three marks
 * each, the oldest leaves), Cover-up (three sizes, big covers small) and
 * Memory (repeat the lit cells). The rules are TttPlusRules, pure and
 * host-tested; this class is the screen: a menu, a board, a side panel.
 *
 * Split in two like the bigger games: TttPlusGame.cpp (flow and input) and
 * TttPlusDraw.cpp (geometry and every pixel). Repaint is per cell: each cell
 * keeps the look it was last painted with and is painted whole, idempotently,
 * only when that look changes. markFullDirty() is for entering a phase. */
class TttPlusGame : public AppGame {
public:
    const char* title() const override;
    void begin(AppContext& host) override;
    void update(AppContext& host, const TouchPoint& touch) override;
    void renderStatic(AppContext& host) override;
    void renderDynamic(AppContext& host) override;
    void resume(AppContext& host, uint32_t awayMs) override;
    Keep keepsGame() const override;

    enum class Mode : uint8_t { Infinite, CoverUp, Memory };
    enum class Phase : uint8_t { Menu, Play };

private:
    // --- flow (TttPlusGame.cpp)
    void startGame(AppContext& host, Mode mode);
    void tapMenu(AppContext& host, const TouchPoint& touch);
    void tapPlay(AppContext& host, const TouchPoint& touch);
    void tapCell(AppContext& host, uint8_t cell);
    void afterMove(AppContext& host);
    void tickComputer(AppContext& host);
    void tickMemory(AppContext& host);
    void startMemoryLevel();
    void finishMemoryTap(AppContext& host, uint8_t cell);
    bool computerSide(uint8_t side) const;
    bool gameOver() const;
    uint8_t turnSide() const;
    uint8_t defaultSize() const;

    // --- drawing (TttPlusDraw.cpp)
    void drawMenu(Ui::Renderer& tft);
    void drawMenuChips(Ui::Renderer& tft);
    void drawBoardFrame(Ui::Renderer& tft);
    void drawPanelStatic(Ui::Renderer& tft);
    void paintCell(Ui::Renderer& tft, uint8_t cell);
    void paintPanel(Ui::Renderer& tft);
    void paintStrike(Ui::Renderer& tft);
    uint16_t cellLook(uint8_t cell) const;
    void forgetDrawn();

    Phase phase_ = Phase::Menu;
    Mode mode_ = Mode::Infinite;
    bool vsComputer_ = true;
    Ttp::Level level_ = Ttp::Level::Easy;

    Ttp::Infinite inf_{};
    Ttp::CoverUp cover_{};
    uint8_t selectedSize_ = 1;        // Cover-up: the size the next tap places
    uint32_t seed_ = 0;
    uint32_t computerAt_ = 0;         // millis() the computer moves at, 0 = idle

    // Memory
    uint8_t memLevel_ = 1;
    uint8_t memShown_ = 0;            // cells of the sequence shown so far
    uint8_t memEntered_ = 0;          // cells the player has repeated
    uint8_t memLit_ = Ttp::NO_CELL;   // the cell lit right now
    uint32_t memNextAt_ = 0;          // when the show takes its next step
    uint32_t memLitUntil_ = 0;        // a tapped pad goes dark at this time
    enum class MemStep : uint8_t { Show, Input, Pause, Done };
    MemStep memStep_ = MemStep::Show;
    bool memFailed_ = false;

    // The visit's tally, shown in the panel.
    uint16_t xWins_ = 0;
    uint16_t oWins_ = 0;
    uint16_t draws_ = 0;

    // What is on the panel.
    uint16_t drawnLook_[Ttp::CELLS] = {};
    uint8_t drawnSize_ = 0xFF;
    uint8_t drawnTurn_ = 0xFF;
    uint8_t drawnStatus_ = 0xFF;
    uint8_t drawnHands_[2][Ttp::SIZES + 1] = {};
    uint8_t drawnMem_[3] = {0xFF, 0xFF, 0xFF};
    uint16_t drawnTally_ = 0xFFFF;
    bool drawnStrike_ = false;
    uint8_t drawnChips_ = 0xFF;
};
