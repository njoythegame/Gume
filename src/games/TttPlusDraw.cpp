// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: Copyright (C) 2026 iamankushpandit <https://github.com/iamankushpandit>
//
// Part of Braino! -- https://github.com/iamankushpandit/Gume
// Free software under GPL-3.0-or-later. Reusing any part of this file, in
// any work, must keep this notice, credit iamankushpandit as the
// author, and stay under the same licence with corresponding source
// offered. See LICENSE and NOTICE.md.

#include "TttPlusGame.h"

#include "games/TttPlusLayout.h"

using namespace TttPlusLayout;

namespace {

/* Half the reach of a mark of each size, in a 60px cell. Infinite uses the
 * largest. */
int16_t reachFor(uint8_t size) {
    switch (size) {
        case 1: return 11;
        case 2: return 17;
        default: return 24;
    }
}

void drawX(Ui::Renderer& tft, int16_t cx, int16_t cy, int16_t r, uint16_t color) {
    const int16_t t = r >= 17 ? 3 : 2;  // the stroke's half-thickness
    for (int16_t d = -t; d <= t; ++d) {
        tft.drawLine(cx - r + d, cy - r, cx + r + d, cy + r, color);
        tft.drawLine(cx + r + d, cy - r, cx - r + d, cy + r, color);
    }
}

void drawO(Ui::Renderer& tft, int16_t cx, int16_t cy, int16_t r, uint16_t color,
           uint16_t ground) {
    const int16_t t = r >= 17 ? 6 : 4;
    tft.fillCircle(cx, cy, r, color);
    tft.fillCircle(cx, cy, r - t, ground);
}

/* Text on a ground we know, anchored by `datum`. Ui::drawLabel paints its
 * glyphs on the theme's background, which is wrong on a card or a button. */
void say(Ui::Renderer& tft, const char* text, int16_t x, int16_t y, uint16_t color,
         uint16_t ground, uint8_t font, uint8_t datum) {
    tft.setTextColor(color, ground);
    tft.setTextDatum(datum);
    tft.drawString(text, x, y, font);
    tft.setTextDatum(TL_DATUM);
}

void drawMark(Ui::Renderer& tft, uint8_t side, int16_t cx, int16_t cy, int16_t r,
              uint16_t color, uint16_t ground) {
    if (side == Ttp::X) {
        drawX(tft, cx, cy, r, color);
    } else if (side == Ttp::O) {
        drawO(tft, cx, cy, r, color, ground);
    }
}

}  // namespace

void TttPlusGame::forgetDrawn() {
    for (uint16_t& look : drawnLook_) {
        look = 0xFFFF;
    }
    drawnSize_ = 0xFF;
    drawnTurn_ = 0xFF;
    drawnStatus_ = 0xFF;
    for (auto& side : drawnHands_) {
        for (uint8_t& n : side) n = 0xFF;
    }
    drawnMem_[0] = drawnMem_[1] = drawnMem_[2] = 0xFF;
    drawnTally_ = 0xFFFF;
    drawnStrike_ = false;
    drawnChips_ = 0xFF;
}

// ---------------------------------------------------------------------------
// The menu
// ---------------------------------------------------------------------------

void TttPlusGame::drawMenu(Ui::Renderer& tft) {
    static const char* const NAMES[3] = {"Infinite", "Cover-up", "Memory"};
    for (uint8_t i = 0; i < 3; ++i) {
        const Rect r = card(i);
        /* A fill and an outline of one rectangle: the d-pad's stop. */
        tft.fillRoundRect(r.x, r.y, r.w, r.h, 8, Ui::panel());
        tft.drawRoundRect(r.x, r.y, r.w, r.h, 8, Ui::outline());
        const int16_t cx = static_cast<int16_t>(r.x + r.w / 2);
        const int16_t cy = static_cast<int16_t>(r.y + 46);
        const uint16_t ground = Ui::panel();
        if (i == 0) {
            /* Three marks, the oldest faded: the whole rule in one picture. */
            drawMark(tft, Ttp::X, cx - 26, cy, 10, blend(xColor(), ground, 5), ground);
            drawMark(tft, Ttp::X, cx, cy, 10, xColor(), ground);
            drawMark(tft, Ttp::X, cx + 26, cy, 10, xColor(), ground);
        } else if (i == 1) {
            /* Three sizes, the big one over the small. */
            drawO(tft, cx - 24, cy + 8, 9, oColor(), ground);
            drawO(tft, cx + 2, cy + 4, 14, oColor(), ground);
            drawX(tft, cx + 22, cy - 6, 17, xColor());
        } else {
            for (uint8_t c = 0; c < Ttp::CELLS; ++c) {
                const int16_t px = static_cast<int16_t>(cx - 28 + (c % 3) * 20);
                const int16_t py = static_cast<int16_t>(cy - 28 + (c / 3) * 20);
                const uint16_t fill = c == 4 ? padColor(c) : blend(padColor(c), ground, 5);
                tft.fillRoundRect(px, py, 16, 16, 3, fill);
            }
        }
        say(tft, NAMES[i], cx, static_cast<int16_t>(r.y + r.h - 20), Ui::text(), ground, 2,
            MC_DATUM);
    }
}

void TttPlusGame::drawMenuChips(Ui::Renderer& tft) {
    const uint8_t code = static_cast<uint8_t>((vsComputer_ ? 1 : 0) |
                                              (level_ == Ttp::Level::Hard ? 2 : 0));
    if (code == drawnChips_) {
        return;
    }
    drawnChips_ = code;
    static const char* const LABELS[2][2] = {{"vs Robot", "2 Players"}, {"Easy", "Hard"}};
    for (uint8_t row = 0; row < 2; ++row) {
        for (uint8_t col = 0; col < 2; ++col) {
            const bool on = row == 0 ? (vsComputer_ == (col == 0))
                                     : (vsComputer_ && (level_ == Ttp::Level::Hard) == (col == 1));
            const bool greyed = row == 1 && !vsComputer_;
            const uint16_t fill = on ? Ui::accent() : Ui::surface();
            const uint16_t ink = greyed ? Ui::muted() : (on ? Ui::onFill(fill) : Ui::text());
            Ui::drawButton(tft, chip(row, col), LABELS[row][col], fill, Ui::outline(), ink);
        }
    }
}

// ---------------------------------------------------------------------------
// The board
// ---------------------------------------------------------------------------

void TttPlusGame::drawBoardFrame(Ui::Renderer& tft) {
    tft.fillRoundRect(BOARD_X - 4, BOARD_Y - 4, BOARD_SIZE + 8, BOARD_SIZE + 8, 8, Ui::panel());
    for (uint8_t i = 1; i < 3; ++i) {
        tft.fillRect(BOARD_X + i * CELL - GRID_LINE / 2, BOARD_Y, GRID_LINE, BOARD_SIZE,
                     Ui::outline());
        tft.fillRect(BOARD_X, BOARD_Y + i * CELL - GRID_LINE / 2, BOARD_SIZE, GRID_LINE,
                     Ui::outline());
    }
}

/* What a cell shows, as one number: a cell is repainted when this changes and
 * at no other time. Bits: side (2), size (2), faded (1); Memory: pad lit. */
uint16_t TttPlusGame::cellLook(uint8_t cell) const {
    if (mode_ == Mode::Memory) {
        return static_cast<uint16_t>(0x100 | (memLit_ == cell ? 1 : 0));
    }
    if (mode_ == Mode::Infinite) {
        const uint8_t side = inf_.cell[cell];
        /* The mark that leaves on its owner's next move is shown faded -- only
         * the mover's, because that is the one about to go. */
        const bool fading = side != Ttp::EMPTY && inf_.winner == Ttp::EMPTY &&
                            side == inf_.turn && Ttp::leavingNext(inf_, side) == cell;
        return static_cast<uint16_t>(side | (3 << 2) | (fading ? 0x10 : 0));
    }
    const Ttp::Piece p = Ttp::top(cover_, cell);
    return static_cast<uint16_t>(p.side | (p.size << 2) |
                                 (cover_.depth[cell] > 1 ? 0x20 : 0));
}

/* One cell, whole: its ground and whatever stands on it. Idempotent, and it
 * never reaches the grid bars, so it needs nothing erased around it. */
void TttPlusGame::paintCell(Ui::Renderer& tft, uint8_t cell) {
    const Rect r = cellRect(cell);
    const int16_t cx = static_cast<int16_t>(r.x + r.w / 2);
    const int16_t cy = static_cast<int16_t>(r.y + r.h / 2);
    const uint16_t ground = Ui::panel();

    if (mode_ == Mode::Memory) {
        const bool lit = memLit_ == cell;
        const uint16_t fill = lit ? padColor(cell) : blend(padColor(cell), ground, 5);
        tft.fillRect(r.x, r.y, r.w, r.h, ground);
        tft.fillRoundRect(r.x + 4, r.y + 4, r.w - 8, r.h - 8, 8, fill);
        tft.drawRoundRect(r.x + 4, r.y + 4, r.w - 8, r.h - 8, 8, fill);
        if (lit) {
            tft.drawRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 9, Ui::text());
        }
        return;
    }

    /* The cell's own stop for the d-pad, in the board's colour. */
    tft.fillRect(r.x, r.y, r.w, r.h, ground);
    tft.drawRect(r.x, r.y, r.w, r.h, ground);

    if (mode_ == Mode::Infinite) {
        const uint8_t side = inf_.cell[cell];
        if (side == Ttp::EMPTY) return;
        const bool fading = (cellLook(cell) & 0x10) != 0;
        const uint16_t color = fading ? blend(sideColor(side), ground, 5) : sideColor(side);
        drawMark(tft, side, cx, cy, reachFor(3), color, ground);
        return;
    }

    const Ttp::Piece p = Ttp::top(cover_, cell);
    if (p.side == Ttp::EMPTY) return;
    if (cover_.depth[cell] > 1) {
        /* Something is underneath: a quiet ring says so, without saying what. */
        tft.drawCircle(cx, cy, r.w / 2 - 2, Ui::muted());
    }
    drawMark(tft, p.side, cx, cy, reachFor(p.size), sideColor(p.side), ground);
}

void TttPlusGame::paintStrike(Ui::Renderer& tft) {
    const int8_t line = mode_ == Mode::Infinite ? inf_.line
                        : mode_ == Mode::CoverUp ? cover_.line : -1;
    if (line < 0 || drawnStrike_) {
        return;
    }
    const Rect a = cellRect(Ttp::LINES[line][0]);
    const Rect b = cellRect(Ttp::LINES[line][2]);
    const int16_t ax = static_cast<int16_t>(a.x + a.w / 2), ay = static_cast<int16_t>(a.y + a.h / 2);
    const int16_t bx = static_cast<int16_t>(b.x + b.w / 2), by = static_cast<int16_t>(b.y + b.h / 2);
    const uint16_t color = Ui::warning();
    for (int16_t d = -2; d <= 2; ++d) {
        tft.drawLine(ax + d, ay, bx + d, by, color);
        tft.drawLine(ax, ay + d, bx, by + d, color);
    }
    drawnStrike_ = true;
}

// ---------------------------------------------------------------------------
// The panel
// ---------------------------------------------------------------------------

void TttPlusGame::drawPanelStatic(Ui::Renderer& tft) {
    Ui::drawButton(tft, NEW_BUTTON, "New", Ui::accent(), Ui::outline(), Ui::onFill(Ui::accent()));
    Ui::drawButton(tft, MENU_BUTTON, "Menu", Ui::surface(), Ui::outline(), Ui::text());
}

void TttPlusGame::paintPanel(Ui::Renderer& tft) {
    /* The status line, as one code: what it says and whose mark it shows. */
    uint8_t status;
    uint8_t shown = turnSide();
    if (mode_ == Mode::Memory) {
        status = static_cast<uint8_t>(memStep_ == MemStep::Done ? 20
                                      : memStep_ == MemStep::Show ? 21
                                      : memStep_ == MemStep::Input ? 22
                                      : memFailed_ ? 23 : 24);
        shown = Ttp::EMPTY;
    } else {
        const uint8_t winner = mode_ == Mode::Infinite ? inf_.winner : cover_.winner;
        if (winner != Ttp::EMPTY) {
            status = 10;
            shown = winner;
        } else if (gameOver()) {
            status = 11;
            shown = Ttp::EMPTY;
        } else if (computerSide(turnSide())) {
            status = 12;
        } else {
            status = vsComputer_ ? 13 : 14;
        }
    }
    if (status != drawnStatus_ || shown != drawnTurn_) {
        drawnStatus_ = status;
        drawnTurn_ = shown;
        const char* text = "";
        switch (status) {
            case 10: text = computerSide(shown) ? "Robot wins" : "wins!"; break;
            case 11: text = "Draw"; break;
            case 12: text = "Robot..."; break;
            case 13: text = "Your turn"; break;
            case 14: text = "to play"; break;
            case 20: text = "You did it!"; break;
            case 21: text = "Watch"; break;
            case 22: text = "Your turn"; break;
            case 23: text = "Again!"; break;
            case 24: text = "Great!"; break;
        }
        tft.fillRoundRect(STATUS_BOX.x, STATUS_BOX.y, STATUS_BOX.w, STATUS_BOX.h, 8, Ui::surface());
        const int16_t cx = static_cast<int16_t>(STATUS_BOX.x + STATUS_BOX.w / 2);
        if (shown != Ttp::EMPTY) {
            /* Whose mark, above what it means: a player who cannot read yet
             * still sees which colour is up. */
            drawMark(tft, shown, cx, STATUS_BOX.y + 15, 10, sideColor(shown), Ui::surface());
            say(tft, text, cx, static_cast<int16_t>(STATUS_BOX.y + STATUS_BOX.h - 12), Ui::text(),
                Ui::surface(), 2, MC_DATUM);
        } else {
            say(tft, text, cx, static_cast<int16_t>(STATUS_BOX.y + STATUS_BOX.h / 2), Ui::text(),
                Ui::surface(), 2, MC_DATUM);
        }
    }

    if (mode_ == Mode::CoverUp) {
        const uint8_t side = cover_.turn;
        const bool mine = !gameOver() && !computerSide(side);
        const uint8_t sizeShown = mine ? selectedSize_ : 0;
        for (uint8_t size = 1; size <= Ttp::SIZES; ++size) {
            const uint8_t left = cover_.hand[side][size];
            const uint8_t code = static_cast<uint8_t>(left | (side << 2) | (mine ? 0x10 : 0));
            if (code == drawnHands_[0][size] && (sizeShown == drawnSize_)) {
                continue;
            }
            drawnHands_[0][size] = code;
            const Rect r = sizeButton(size);
            const bool picked = mine && size == selectedSize_;
            const uint16_t fill = picked ? Ui::accent() : Ui::surface();
            tft.fillRoundRect(r.x, r.y, r.w, r.h, 6, fill);
            tft.drawRoundRect(r.x, r.y, r.w, r.h, 6, picked ? Ui::text() : Ui::outline());
            const uint16_t ink = left == 0 ? Ui::muted() : sideColor(side);
            drawMark(tft, side, r.x + 24, r.y + r.h / 2, static_cast<int16_t>(2 + size * 3),
                     ink, fill);
            char buf[6];
            snprintf(buf, sizeof(buf), "x%u", static_cast<unsigned>(left));
            say(tft, buf, static_cast<int16_t>(r.x + 50), static_cast<int16_t>(r.y + r.h / 2),
                picked ? Ui::onFill(fill) : Ui::text(), fill, 2, ML_DATUM);
        }
        drawnSize_ = sizeShown;
        return;
    }

    if (mode_ == Mode::Memory) {
        const uint8_t entered = memStep_ == MemStep::Input ? memEntered_ : 0;
        if (drawnMem_[0] == memLevel_ && drawnMem_[1] == entered) {
            return;
        }
        drawnMem_[0] = memLevel_;
        drawnMem_[1] = entered;
        tft.fillRect(MIDDLE.x, MIDDLE.y, MIDDLE.w, MIDDLE.h, Ui::bg());
        char buf[16];
        snprintf(buf, sizeof(buf), "Level %u/%u", static_cast<unsigned>(memLevel_),
                 static_cast<unsigned>(Ttp::LEVELS));
        say(tft, buf, static_cast<int16_t>(MIDDLE.x + MIDDLE.w / 2),
            static_cast<int16_t>(MIDDLE.y + 12), Ui::text(), Ui::bg(), 2, MC_DATUM);
        /* One dot per cell of the sequence, filled as they are repeated. */
        const uint8_t len = Ttp::memoryLength(memLevel_);
        const int16_t step = static_cast<int16_t>(MIDDLE.w / (Ttp::MAX_LENGTH + 1));
        const int16_t x0 = static_cast<int16_t>(MIDDLE.x + (MIDDLE.w - step * (len - 1)) / 2);
        for (uint8_t i = 0; i < len; ++i) {
            const int16_t x = static_cast<int16_t>(x0 + i * step);
            const int16_t y = static_cast<int16_t>(MIDDLE.y + 40);
            if (i < entered) {
                tft.fillCircle(x, y, 3, Ui::success());
            } else {
                tft.drawCircle(x, y, 3, Ui::muted());
            }
        }
        return;
    }

    // Infinite: the tally, and the rule in four words.
    const uint16_t tally = static_cast<uint16_t>((xWins_ & 0x3F) | ((oWins_ & 0x3F) << 6));
    if (tally == drawnTally_) {
        return;
    }
    drawnTally_ = tally;
    tft.fillRect(MIDDLE.x, MIDDLE.y, MIDDLE.w, MIDDLE.h, Ui::bg());
    for (uint8_t i = 0; i < 2; ++i) {
        const uint8_t side = i == 0 ? Ttp::X : Ttp::O;
        const int16_t y = static_cast<int16_t>(MIDDLE.y + 14 + i * 30);
        drawMark(tft, side, MIDDLE.x + 16, y, 9, sideColor(side), Ui::bg());
        char buf[8];
        snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(side == Ttp::X ? xWins_ : oWins_));
        say(tft, buf, static_cast<int16_t>(MIDDLE.x + 34), y, Ui::text(), Ui::bg(), 2, ML_DATUM);
    }
    say(tft, "3 marks each", static_cast<int16_t>(MIDDLE.x + MIDDLE.w / 2),
        static_cast<int16_t>(MIDDLE.y + MIDDLE.h - 8), Ui::muted(), Ui::bg(), 1, MC_DATUM);
}

// ---------------------------------------------------------------------------
// Render
// ---------------------------------------------------------------------------

void TttPlusGame::renderStatic(AppContext& host) {
    Ui::Renderer& tft = host.display();
    Ui::clear(tft);
    host.drawTopBar(title());
    forgetDrawn();
    if (phase_ == Phase::Menu) {
        drawMenu(tft);
        return;
    }
    drawBoardFrame(tft);
    drawPanelStatic(tft);
}

void TttPlusGame::renderDynamic(AppContext& host) {
    Ui::Renderer& tft = host.display();
    if (phase_ == Phase::Menu) {
        drawMenuChips(tft);
        return;
    }
    for (uint8_t c = 0; c < Ttp::CELLS; ++c) {
        const uint16_t look = cellLook(c);
        if (look != drawnLook_[c]) {
            paintCell(tft, c);
            drawnLook_[c] = look;
            /* A repainted cell under the strike cuts it; draw it again. */
            drawnStrike_ = false;
        }
    }
    paintStrike(tft);
    paintPanel(tft);
}
