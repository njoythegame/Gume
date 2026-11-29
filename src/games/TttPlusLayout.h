// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: Copyright (C) 2026 iamankushpandit <https://github.com/iamankushpandit>
//
// Part of Braino! -- https://github.com/iamankushpandit/Gume
// Free software under GPL-3.0-or-later. Reusing any part of this file, in
// any work, must keep this notice, credit iamankushpandit as the
// author, and stay under the same licence with corresponding source
// offered. See LICENSE and NOTICE.md.

#pragma once

/* Every rectangle and colour Tic-Tac-Toe Plus draws with, in one place, for
 * TttPlusGame.cpp (hit tests) and TttPlusDraw.cpp (painting). A clear box is
 * always one of these, never a number typed at the call site. */

#include "BoardConfig.h"
#include "games/TttPlusRules.h"
#include "ui/Ui.h"

namespace TttPlusLayout {

// The play screen: a square board on the left, a panel on the right.
constexpr int16_t BOARD_X = 10;
constexpr int16_t BOARD_Y = TOP_BAR_HEIGHT + 8;
constexpr int16_t CELL = 64;
constexpr int16_t BOARD_SIZE = CELL * 3;
constexpr Rect BOARD_RECT{BOARD_X, BOARD_Y, BOARD_SIZE, BOARD_SIZE};
constexpr int16_t GRID_LINE = 4;               // the bars between cells
constexpr int16_t CELL_INSET = GRID_LINE / 2;  // a cell's paint stays off them

constexpr int16_t PANEL_X = BOARD_X + BOARD_SIZE + 10;
constexpr int16_t PANEL_W = GAME_CANVAS_WIDTH - 8 - PANEL_X;
constexpr Rect STATUS_BOX{PANEL_X, BOARD_Y, PANEL_W, 48};

constexpr int16_t BUTTON_H = 34;
constexpr int16_t BUTTON_Y = BOARD_Y + BOARD_SIZE - BUTTON_H;
constexpr int16_t HALF_W = (PANEL_W - 4) / 2;
constexpr Rect NEW_BUTTON{PANEL_X, BUTTON_Y, HALF_W, BUTTON_H};
constexpr Rect MENU_BUTTON{static_cast<int16_t>(PANEL_X + PANEL_W - HALF_W), BUTTON_Y,
                           HALF_W, BUTTON_H};

// Between the status box and the buttons: the size pickers in Cover-up,
// the tally and the level in the other two.
constexpr int16_t MIDDLE_Y = STATUS_BOX.y + STATUS_BOX.h + 6;
constexpr int16_t MIDDLE_H = BUTTON_Y - 6 - MIDDLE_Y;
constexpr Rect MIDDLE{PANEL_X, MIDDLE_Y, PANEL_W, MIDDLE_H};
constexpr int16_t SIZE_GAP = 4;
constexpr int16_t SIZE_H = (MIDDLE_H - 2 * SIZE_GAP) / 3;
static_assert(SIZE_H >= 24, "the size pickers must stay big enough to press");
static_assert(PANEL_W >= 90, "the panel must fit the size pickers");

/* Size 3 at the top: the big piece is the one a player reaches for. */
constexpr Rect sizeButton(uint8_t size) {
    return Rect{PANEL_X,
                static_cast<int16_t>(MIDDLE_Y + (Ttp::SIZES - size) * (SIZE_H + SIZE_GAP)),
                PANEL_W, SIZE_H};
}

constexpr Rect cellRect(uint8_t cell) {
    return Rect{static_cast<int16_t>(BOARD_X + (cell % 3) * CELL + CELL_INSET),
                static_cast<int16_t>(BOARD_Y + (cell / 3) * CELL + CELL_INSET),
                static_cast<int16_t>(CELL - 2 * CELL_INSET),
                static_cast<int16_t>(CELL - 2 * CELL_INSET)};
}

// The menu: three game cards, then two rows of two choices.
constexpr int16_t CARD_Y = TOP_BAR_HEIGHT + 8;
constexpr int16_t CARD_W = 96;
constexpr int16_t CARD_H = 116;
constexpr int16_t CARD_GAP = (GAME_CANVAS_WIDTH - 2 * 10 - 3 * CARD_W) / 2;
constexpr Rect card(uint8_t i) {
    return Rect{static_cast<int16_t>(10 + i * (CARD_W + CARD_GAP)), CARD_Y, CARD_W, CARD_H};
}
constexpr int16_t CHIP_H = 28;
constexpr int16_t CHIP_W = (GAME_CANVAS_WIDTH - 2 * 10 - 8) / 2;
constexpr int16_t CHIP_ROW1 = CARD_Y + CARD_H + 8;
constexpr int16_t CHIP_ROW2 = CHIP_ROW1 + CHIP_H + 6;
static_assert(CHIP_ROW2 + CHIP_H <= GAME_CANVAS_HEIGHT - 2, "menu runs off the canvas");
constexpr Rect chip(uint8_t row, uint8_t col) {
    return Rect{static_cast<int16_t>(10 + col * (CHIP_W + 8)),
                row == 0 ? CHIP_ROW1 : CHIP_ROW2, CHIP_W, CHIP_H};
}

// The two marks. Fixed hues, like Cinnamon's pads: they are the game, and
// they are fills, so nothing has to be read off them.
inline uint16_t xColor() { return Ui::rgb(232, 72, 60); }
inline uint16_t oColor() { return Ui::rgb(40, 140, 240); }
inline uint16_t sideColor(uint8_t side) { return side == Ttp::X ? xColor() : oColor(); }

// Memory's nine pads, one hue each so a sequence can be remembered by colour.
inline uint16_t padColor(uint8_t cell) {
    static const uint8_t rgb[Ttp::CELLS][3] = {
        {232, 72, 60},  {245, 150, 40}, {240, 205, 40},
        {110, 200, 70}, {40, 175, 150}, {40, 140, 240},
        {120, 90, 230}, {215, 80, 190}, {150, 110, 80},
    };
    return Ui::rgb(rgb[cell][0], rgb[cell][1], rgb[cell][2]);
}

/* a -> b by t/8, channel by channel, in RGB565. */
inline uint16_t blend(uint16_t a, uint16_t b, uint8_t eighths) {
    const int32_t ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
    const int32_t br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
    const int32_t r = ar + (br - ar) * eighths / 8;
    const int32_t g = ag + (bg - ag) * eighths / 8;
    const int32_t bl = ab + (bb - ab) * eighths / 8;
    return static_cast<uint16_t>((r << 11) | (g << 5) | bl);
}

// Timing, in milliseconds.
constexpr uint32_t COMPUTER_DELAY_MS = 650;  // so a young player sees it move
constexpr uint32_t MEM_ON_MS = 520;
constexpr uint32_t MEM_GAP_MS = 220;
constexpr uint32_t MEM_TAP_MS = 260;
constexpr uint32_t MEM_BETWEEN_MS = 900;

}  // namespace TttPlusLayout
