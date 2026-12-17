// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That a trail lights its path ahead of it and leaves only the new time behind it.

#include "Trail.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Animation/TrailFixture.h"

namespace {

/*!
 * Test that the head of a trail lights the pixels of its path one a step, and that the tail
 * follows it kLength pixels behind and turns off what is not part of the new time.
 *
 * - kLength + 2 steps on a dark display: the last kLength + 1 pixels lit, of the two before them
 *   only the letters of the new time.
 */
TEST_F(TrailTest, LightsAheadAndLeavesTheNewTimeBehind) {
  Trail trail;
  ClockWords const words{WordsAt(10u, 40u)};

  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  Display::GetInstance().Clear();

  for (uint8_t step{0u}; step < (kLength + 2u); step++) {
    EXPECT_TRUE(trail.Step(words.GetWordsList(), &InIndexOrder, kLength))
        << "step " << +step << " must leave the trail on its path";
  }

  PixelBufferType const now{ReadPixels()};
  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    bool const is_behind_the_tail{index < 2u};
    bool const is_in_the_trail{(index >= 2u) && (index < (kLength + 2u))};
    bool const expected{is_in_the_trail || (is_behind_the_tail && IsPixelLit(target, index))};
    EXPECT_EQ(IsPixelLit(now, index), expected) << "pixel " << +index;
  }
}

/*!
 * Test that the head stops at the end of the path and the tail catches up, so that a trail takes
 * DISPLAY_NUMBER_OF_LEDS + kLength steps and leaves the new time alone.
 *
 * - Every step but the last: the trail is on its path.
 * - The last: it has left it, and the display shows the letters of the new time and no other.
 * - Reset() puts it back to the start of its path.
 */
TEST_F(TrailTest, CatchesUpAtTheEndOfItsPath) {
  Trail trail;
  ClockWords const words{WordsAt(10u, 40u)};

  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  Display::GetInstance().Clear();

  unsigned steps{1u};
  while (trail.Step(words.GetWordsList(), &InIndexOrder, kLength) &&
         (steps <= (DISPLAY_NUMBER_OF_LEDS + kLength))) {
    steps++;
  }
  EXPECT_EQ(steps, DISPLAY_NUMBER_OF_LEDS + kLength) << "a trail must take that many steps";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "and leave only the new time behind";

  trail.Reset();
  Display::GetInstance().Clear();
  EXPECT_TRUE(trail.Step(words.GetWordsList(), &InIndexOrder, kLength))
      << "a trail reset must start again";
  EXPECT_TRUE(IsPixelLit(ReadPixels(), 0u)) << "at the first pixel of its path";
}

}  // namespace
