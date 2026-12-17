// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/Effects/AnimationRippleTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONRIPPLEFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONRIPPLEFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <algorithm>

#include "Display.h"
#include "Pixels.h"

// The distances of the pixels from the centre of the display, as the ripple's ring meets them.
class AnimationRippleTest : public testing::Test {
 protected:
  // The width of the ring, in half pixels.
  static constexpr unsigned kRingWidth{2u};

  // The square of the distance of a pixel from the centre of the display, in half pixels.
  static unsigned DistanceSquared(uint8_t index) {
    int const columns{static_cast<int>(DISPLAY_NUMBER_OF_COLUMNS)};
    int const rows{static_cast<int>(DISPLAY_NUMBER_OF_ROWS)};
    int const column{index % columns};
    int const row{index / columns};
    int const dx{(2 * column) - (columns - 1)};
    int const dy{(2 * row) - (rows - 1)};
    return static_cast<unsigned>((dx * dx) + (dy * dy));
  }

  // The largest square of a distance from the centre over every pixel of the display.
  static unsigned LargestDistanceSquared() {
    unsigned largest{0u};
    for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
      largest = std::max(largest, DistanceSquared(index));
    }
    return largest;
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONRIPPLEFIXTURE_H_
