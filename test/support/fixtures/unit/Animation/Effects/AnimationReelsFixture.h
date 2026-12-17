// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/Effects/AnimationReelsTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONREELSFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONREELSFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>
#include <cstddef>

#include "AnimationReels.h"
#include "Display.h"
#include "utl/bit.h"

// The columns of the display, read as the reels turn them.
class AnimationReelsTest : public testing::Test {
 protected:
  using ColumnsType = std::array<Display::PixelColumnType, DISPLAY_NUMBER_OF_COLUMNS>;

  // The rows of the display, as an unsigned for the arithmetic of the cases.
  static constexpr unsigned kRows{DISPLAY_NUMBER_OF_ROWS};
  // The steps after which the reel of `column` stops: it starts to take the new time
  // AnimationReels::kStopDelay steps after the one left of it, and takes a step per row.
  static constexpr unsigned StopStep(unsigned column) {
    return (column * AnimationReels::kStopDelay) + kRows;
  }

  // The columns the display shows.
  static ColumnsType ReadColumns() {
    ColumnsType columns{};
    for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      columns[column] = Display::GetInstance().GetPixelColumn(column);
    }
    return columns;
  }

  // `pixel_column` rolled down by `steps` rows, the bottom row coming in again at the top.
  static Display::PixelColumnType RolledDown(Display::PixelColumnType pixel_column,
                                             unsigned steps) {
    using Bits = utl::Bit<unsigned>;
    unsigned const all{Bits::ToMask(static_cast<uint8_t>(kRows)) - 1u};
    auto const rows{static_cast<uint8_t>(steps % kRows)};
    auto const back{static_cast<uint8_t>(kRows - rows)};
    unsigned const down{Bits::ReadBitGroup(Bits::ShiftUp(pixel_column, rows), all)};
    unsigned const around{Bits::ShiftDown(pixel_column, back)};
    return static_cast<Display::PixelColumnType>(Bits::Combine(down, around));
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONREELSFIXTURE_H_
