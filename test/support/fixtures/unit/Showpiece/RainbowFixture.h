// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Showpiece/RainbowTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SHOWPIECE_RAINBOWFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SHOWPIECE_RAINBOWFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>

#include "Display.h"
#include "Pixel.h"
#include "test/support/clock_face.h"

// The colours of single pixels of a picture of the strip's buffer.
class RainbowTest : public testing::Test {
 protected:
  // The colour of the pixel at `column` and `row`, red, green and blue, which compares and prints.
  static std::array<int, 3> ColourAt(PixelBufferType const& pixels, uint8_t column, uint8_t row) {
    Pixel const pixel{pixels[Display::ColumnAndRowToIndex(column, row)]};
    return {pixel.GetRed(), pixel.GetGreen(), pixel.GetBlue()};
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SHOWPIECE_RAINBOWFIXTURE_H_
