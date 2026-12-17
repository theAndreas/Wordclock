// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the spiral winds from the edge to the centre and leaves the new time behind it.

#include "AnimationSpiral.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>
#include <cstdlib>

#include "Animation.h"
#include "AnimationError.h"
#include "Animations.h"
#include "ClockError.h"
#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the path of the spiral takes every pixel once, each a neighbour of the one before,
 * from the top left corner clockwise along the edge, and ends in the centre.
 *
 * - Position 0 is the top left corner, the next ones run along the top row.
 * - Every pixel comes once, and each position is a step up, down, left or right of the last.
 * - The last position lies in the middle two rows and the middle three columns.
 * - A position past the path gives an index off the grid.
 */
TEST(AnimationSpiralTest, WindsFromTheEdgeToTheCentreThroughEveryPixel) {
  std::array<bool, DISPLAY_NUMBER_OF_LEDS> seen{};

  EXPECT_EQ(AnimationSpiral::ToSpiral(0u), Display::ColumnAndRowToIndex(0u, 0u))
      << "the spiral must start in the top left corner";
  EXPECT_EQ(AnimationSpiral::ToSpiral(1u), Display::ColumnAndRowToIndex(1u, 0u))
      << "and run along the top row";

  for (uint8_t position{0u}; position < DISPLAY_NUMBER_OF_LEDS; position++) {
    Display::IndexType const index{AnimationSpiral::ToSpiral(position)};
    ASSERT_TRUE(Display::IsIndexValid(index)) << "position " << +position << " must be a pixel";
    EXPECT_FALSE(seen[index]) << "pixel " << +index << " must come once";
    seen[index] = true;

    if (position != 0u) {
      Display::IndexType const last{AnimationSpiral::ToSpiral(static_cast<uint8_t>(position - 1u))};
      int const columns{std::abs(Display::IndexToColumn(index) - Display::IndexToColumn(last))};
      int const rows{std::abs(Display::IndexToRow(index) - Display::IndexToRow(last))};
      EXPECT_EQ(columns + rows, 1) << "position " << +position << " must neighbour the last";
    }
  }

  Display::IndexType const end{AnimationSpiral::ToSpiral(DISPLAY_NUMBER_OF_LEDS - 1u)};
  EXPECT_TRUE((Display::IndexToRow(end) >= 4u) && (Display::IndexToRow(end) <= 5u) &&
              (Display::IndexToColumn(end) >= 4u) && (Display::IndexToColumn(end) <= 6u))
      << "the spiral must end in the centre";
  EXPECT_FALSE(Display::IsIndexValid(AnimationSpiral::ToSpiral(DISPLAY_NUMBER_OF_LEDS)))
      << "a position past the path must be off the grid";
}

/*!
 * Test that Animations runs the spiral, a step per pixel and its length to catch up, to the new
 * time.
 */
TEST(AnimationSpiralTest, RunsAsAnAnimationToTheNewTime) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  // The face the spiral starts from: only the end is compared.
  static_cast<void>(DrawClockFace(10u, 35u));

  animations.SetAnimation(Animations::AnimationIdType::kSpiral);
  animations.SetTime(10u, 40u);
  EXPECT_EQ(RunAnimationToItsEnd(),
            static_cast<int>(DISPLAY_NUMBER_OF_LEDS) + static_cast<int>(ANIMATION_SPIRAL_LENGTH))
      << "the spiral must take a step per pixel and its length";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "and end on the new time";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that the spiral refuses a time it cannot show, and that a time it is given while it runs
 * is the one it ends on. Animations does not pass a time on to a running animation, so the case
 * drives the spiral itself.
 *
 * - A step while idle: nothing drawn.
 * - An invalid time: kInvalidTime, and the spiral stays idle.
 * - A newer time while it runs: kBusy, and it ends on the newer time all the same.
 */
TEST(AnimationSpiralTest, RefusesAnInvalidTimeAndEndsOnTheNewest) {
  AnimationSpiral spiral;
  spiral.Init();

  StartFromADefaultDisplay();
  PixelBufferType const newest{DrawClockFace(10u, 45u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};

  spiral.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), previous)) << "an idle spiral must draw nothing";

  EXPECT_EQ(spiral.SetTime(24u, 0u), ClockError::kInvalidTime) << "hour 24 must be refused";
  EXPECT_EQ(spiral.GetState(), Animation::StateType::kIdle) << "and the spiral must stay idle";

  EXPECT_TRUE(spiral.SetTime(10u, 40u).IsOk()) << "a valid time must start the spiral";
  spiral.Task();
  EXPECT_EQ(spiral.SetTime(10u, 45u), AnimationError::kBusy)
      << "a time given while it runs must be answered as busy";

  int steps{0};
  while ((spiral.GetState() != Animation::StateType::kIdle) &&
         (steps < (2 * static_cast<int>(DISPLAY_NUMBER_OF_LEDS)))) {
    spiral.Task();
    steps++;
  }
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), newest)) << "the spiral must end on the newest time";
}

}  // namespace
