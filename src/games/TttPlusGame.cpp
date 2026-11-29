// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: Copyright (C) 2026 iamankushpandit <https://github.com/iamankushpandit>
//
// Part of Braino! -- https://github.com/iamankushpandit/Gume
// Free software under GPL-3.0-or-later. Reusing any part of this file, in
// any work, must keep this notice, credit iamankushpandit as the
// author, and stay under the same licence with corresponding source
// offered. See LICENSE and NOTICE.md.

#include "TttPlusGame.h"

#include "engine/AppRegistry.h"
#include "games/TttPlusLayout.h"
#include "ui/Stops.h"

using namespace TttPlusLayout;

namespace {
constexpr AppMetadata TTT_PLUS_METADATA = {
    "tttplus",
    "X & O Plus",
    nullptr,
    "three new games",
    "X & O Plus",
    "Infinite, Cover-up and Memory on a 3x3 grid.",
    nullptr,
    LauncherIcon::TttPlus,
    40,
    true,
};
}

const AppMetadata& tttPlusAppMetadata() {
    return TTT_PLUS_METADATA;
}

const char* TttPlusGame::title() const {
    return tttPlusAppMetadata().title;
}

void TttPlusGame::begin(AppContext& host) {
    (void)host;
    phase_ = Phase::Menu;
    computerAt_ = 0;
    xWins_ = oWins_ = draws_ = 0;
    markFullDirty();
}

/* A game under way is worth asking about; the menu and a finished game are
 * not. Memory counts as under way once a level is passed or a pad pressed. */
Game::Keep TttPlusGame::keepsGame() const {
    if (phase_ == Phase::Menu || gameOver()) {
        return Keep::No;
    }
    switch (mode_) {
        case Mode::Infinite:
            return inf_.moves > 0 ? Keep::Ask : Keep::No;
        case Mode::CoverUp:
            return cover_.moves > 0 ? Keep::Ask : Keep::No;
        case Mode::Memory:
            return (memLevel_ > 1 || memEntered_ > 0) ? Keep::Ask : Keep::No;
    }
    return Keep::No;
}

/* Time away is not counted: the computer's pause and the Memory show carry on
 * from where they were, rather than firing at once. */
void TttPlusGame::resume(AppContext& host, uint32_t awayMs) {
    (void)host;
    movedOn(computerAt_, awayMs);
    movedOn(memNextAt_, awayMs);
    movedOn(memLitUntil_, awayMs);
}

bool TttPlusGame::gameOver() const {
    switch (mode_) {
        case Mode::Infinite:
            return inf_.winner != Ttp::EMPTY;
        case Mode::CoverUp:
            return Ttp::over(cover_);
        case Mode::Memory:
            return memStep_ == MemStep::Done;
    }
    return false;
}

uint8_t TttPlusGame::turnSide() const {
    return mode_ == Mode::CoverUp ? cover_.turn : inf_.turn;
}

bool TttPlusGame::computerSide(uint8_t side) const {
    return vsComputer_ && mode_ != Mode::Memory && side == Ttp::O;
}

/* The smallest size the side to move still holds: a young player's first tap
 * places something, and the big pieces stay for covering. */
uint8_t TttPlusGame::defaultSize() const {
    for (uint8_t size = 1; size <= Ttp::SIZES; ++size) {
        if (cover_.hand[cover_.turn][size] > 0) {
            return size;
        }
    }
    return 1;
}

void TttPlusGame::startGame(AppContext& host, Mode mode) {
    mode_ = mode;
    phase_ = Phase::Play;
    seed_ = esp_random();
    computerAt_ = 0;
    Ttp::reset(inf_);
    Ttp::reset(cover_);
    selectedSize_ = defaultSize();
    if (mode == Mode::Memory) {
        memLevel_ = 1;
        startMemoryLevel();
    }
    host.playSound(Sound::Select);
    markFullDirty();
}

void TttPlusGame::update(AppContext& host, const TouchPoint& touch) {
    if (phase_ == Phase::Menu) {
        Ui::clearBoardStops();
        if (touch.justPressed) {
            tapMenu(host, touch);
        }
        return;
    }

    if (computerAt_ != 0 && millis() >= computerAt_) {
        computerAt_ = 0;
        tickComputer(host);
    }
    if (mode_ == Mode::Memory) {
        tickMemory(host);
    }

    const bool live = !gameOver() && computerAt_ == 0 &&
                      (mode_ != Mode::Memory || memStep_ == MemStep::Input);
    Ui::setBoardStops(BOARD_RECT, live);

    if (touch.justPressed) {
        tapPlay(host, touch);
    }
}

void TttPlusGame::tapMenu(AppContext& host, const TouchPoint& touch) {
    for (uint8_t i = 0; i < 3; ++i) {
        if (card(i).contains(touch.x, touch.y, TOUCH_HIT_SLOP)) {
            startGame(host, static_cast<Mode>(i));
            return;
        }
    }
    for (uint8_t col = 0; col < 2; ++col) {
        if (chip(0, col).contains(touch.x, touch.y, TOUCH_HIT_SLOP)) {
            vsComputer_ = col == 0;
            host.playSound(Sound::Tap);
            markDirty();
            return;
        }
        if (vsComputer_ && chip(1, col).contains(touch.x, touch.y, TOUCH_HIT_SLOP)) {
            level_ = col == 0 ? Ttp::Level::Easy : Ttp::Level::Hard;
            host.playSound(Sound::Tap);
            markDirty();
            return;
        }
    }
}

void TttPlusGame::tapPlay(AppContext& host, const TouchPoint& touch) {
    if (MENU_BUTTON.contains(touch.x, touch.y, TOUCH_HIT_SLOP)) {
        phase_ = Phase::Menu;
        computerAt_ = 0;
        host.playSound(Sound::Select);
        markFullDirty();
        return;
    }
    if (NEW_BUTTON.contains(touch.x, touch.y, TOUCH_HIT_SLOP)) {
        startGame(host, mode_);
        return;
    }
    if (mode_ == Mode::CoverUp && !gameOver() && !computerSide(cover_.turn)) {
        for (uint8_t size = 1; size <= Ttp::SIZES; ++size) {
            if (sizeButton(size).contains(touch.x, touch.y, TOUCH_HIT_SLOP)) {
                if (cover_.hand[cover_.turn][size] > 0) {
                    selectedSize_ = size;
                    host.playSound(Sound::Tap);
                    markDirty();
                } else {
                    host.beepError();
                }
                return;
            }
        }
    }
    if (!BOARD_RECT.contains(touch.x, touch.y, 0)) {
        return;
    }
    /* A finished game: a tap on the board starts the next one, the way the
     * classic grid does -- a young player's next move is to tap the board. */
    if (gameOver()) {
        startGame(host, mode_);
        return;
    }
    const uint8_t col = static_cast<uint8_t>(constrain((touch.x - BOARD_X) / CELL, 0, 2));
    const uint8_t row = static_cast<uint8_t>(constrain((touch.y - BOARD_Y) / CELL, 0, 2));
    tapCell(host, static_cast<uint8_t>(row * 3 + col));
}

void TttPlusGame::tapCell(AppContext& host, uint8_t cell) {
    if (mode_ == Mode::Memory) {
        if (memStep_ == MemStep::Input) {
            finishMemoryTap(host, cell);
        }
        return;
    }
    if (computerAt_ != 0 || computerSide(turnSide())) {
        return;  // the computer's turn: the board waits
    }
    bool played = false;
    if (mode_ == Mode::Infinite) {
        played = Ttp::play(inf_, cell);
    } else {
        played = Ttp::play(cover_, cell, selectedSize_);
    }
    if (!played) {
        host.beepError();
        return;
    }
    afterMove(host);
}

/* Everything a move leads to, whoever made it: the result, the sound, the
 * next size to offer, and whether the computer is up. */
void TttPlusGame::afterMove(AppContext& host) {
    markDirty();
    if (gameOver()) {
        const uint8_t winner = mode_ == Mode::Infinite ? inf_.winner : cover_.winner;
        if (winner == Ttp::X) ++xWins_;
        else if (winner == Ttp::O) ++oWins_;
        else ++draws_;
        if (winner == Ttp::EMPTY) {
            host.playSound(Sound::GameOver);
        } else if (computerSide(winner)) {
            /* The computer winning is the player losing. */
            host.playSound(Sound::GameOver);
        } else {
            host.pulseRgb(0, 255, 40, 450);
            host.playSound(Sound::Victory);
        }
        return;
    }
    if (mode_ == Mode::CoverUp) {
        selectedSize_ = defaultSize();
    }
    if (computerSide(turnSide())) {
        host.playSound(Sound::Tap);
        computerAt_ = millis() + COMPUTER_DELAY_MS;
        if (computerAt_ == 0) computerAt_ = 1;
    } else if (vsComputer_) {
        host.playSound(Sound::YourTurn);
    } else {
        host.playSound(Sound::Tap);
    }
}

void TttPlusGame::tickComputer(AppContext& host) {
    if (gameOver() || !computerSide(turnSide())) {
        return;
    }
    const uint32_t seed = Ttp::mix(seed_, mode_ == Mode::Infinite ? inf_.moves : cover_.moves);
    bool played = false;
    if (mode_ == Mode::Infinite) {
        const uint8_t cell = Ttp::chooseInfinite(inf_, level_, seed);
        played = cell != Ttp::NO_CELL && Ttp::play(inf_, cell);
    } else {
        const Ttp::CoverMove m = Ttp::chooseCoverUp(cover_, level_, seed);
        played = m.cell != Ttp::NO_CELL && Ttp::play(cover_, m.cell, m.size);
    }
    if (played) {
        afterMove(host);
    }
}

// ---------------------------------------------------------------------------
// Memory
// ---------------------------------------------------------------------------

void TttPlusGame::startMemoryLevel() {
    memShown_ = 0;
    memEntered_ = 0;
    memLit_ = Ttp::NO_CELL;
    memLitUntil_ = 0;
    memFailed_ = false;
    memStep_ = MemStep::Show;
    memNextAt_ = millis() + MEM_BETWEEN_MS;
    markDirty();
}

void TttPlusGame::tickMemory(AppContext& host) {
    const uint32_t now = millis();
    if (memStep_ != MemStep::Show && memLit_ != Ttp::NO_CELL && memLitUntil_ != 0 &&
        now >= memLitUntil_) {
        memLit_ = Ttp::NO_CELL;
        memLitUntil_ = 0;
        markDirty();
    }
    switch (memStep_) {
        case MemStep::Show:
            if (now < memNextAt_) {
                return;
            }
            if (memLit_ != Ttp::NO_CELL) {
                memLit_ = Ttp::NO_CELL;
                ++memShown_;
                memNextAt_ = now + MEM_GAP_MS;
                if (memShown_ >= Ttp::memoryLength(memLevel_)) {
                    memStep_ = MemStep::Input;
                    host.playSound(Sound::YourTurn);
                }
            } else {
                memLit_ = Ttp::memoryCell(seed_, memShown_);
                memNextAt_ = now + MEM_ON_MS;
                host.playSound(Sound::Reveal);
            }
            markDirty();
            return;
        case MemStep::Pause:
            if (now >= memNextAt_) {
                if (!memFailed_) {
                    ++memLevel_;
                }
                startMemoryLevel();
            }
            return;
        case MemStep::Input:
        case MemStep::Done:
            return;
    }
}

void TttPlusGame::finishMemoryTap(AppContext& host, uint8_t cell) {
    const uint32_t now = millis();
    memLit_ = cell;
    memLitUntil_ = now + MEM_TAP_MS;
    markDirty();
    if (cell != Ttp::memoryCell(seed_, memEntered_)) {
        /* The same level again, the same cells: a miss is a second look, not
         * a new puzzle. */
        host.beepError();
        memFailed_ = true;
        memStep_ = MemStep::Pause;
        memNextAt_ = now + MEM_BETWEEN_MS;
        return;
    }
    ++memEntered_;
    if (memEntered_ < Ttp::memoryLength(memLevel_)) {
        host.playSound(Sound::Tap);
        return;
    }
    host.pulseRgb(0, 255, 40, 450);
    if (memLevel_ >= Ttp::LEVELS) {
        memStep_ = MemStep::Done;
        ++xWins_;
        host.playSound(Sound::Victory);
        return;
    }
    host.playSound(Sound::LevelUp);
    memFailed_ = false;
    memStep_ = MemStep::Pause;
    memNextAt_ = now + MEM_BETWEEN_MS;
}
