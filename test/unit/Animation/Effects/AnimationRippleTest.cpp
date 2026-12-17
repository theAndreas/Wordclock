// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the ripple's ring travels out from the centre and leaves the new time behind it.

#include "AnimationRipple.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <algorithm>

#include "Animation.h"
#include "AnimationError.h"
#include "Animations.h"
#include "ClockError.h"
#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

// Whether the pixel at `index` is lit in `pixels`.
bool IsLit(PixelBufferType const& pixels, uint8_t index) {
  return (pixels[index].GetRed() != 0u) || (pixels[index].GetGreen() != 0u) ||
         (pixels[index].GetBlue() != 0u);
}

// The square of the distance of a pixel from the centre of the display, in half pixels.
unsigned DistanceSquared(uint8_t index) {
  int const columns{static_cast<int>(DISPLAY_NUMBER_OF_COLUMNS)};
  int const rows{static_cast<int>(DISPLAY_NUMBER_OF_ROWS)};
  int const column{index % columns};
  int const row{index / columns};
  int const dx{(2 * column) - (columns - 1)};
  int const dy{(2 * row) - (rows - 1)};
  return static_cast<unsigned>((dx * dx) + (dy * dy));
}

// How far from the centre a pixel is, as the pixels of a display take it: the largest distance.
unsigned LargestDistanceSquared() {
  unsigned largest{0u};
  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    largest = std::max(largest, DistanceSquared(index));
  }
  return largest;
}

/*!
 * Test that after each step the display shows the new time inside the ring, the ring lit, and the
 * previous time outside it, and that the ring grows by a half pixel a step until it has left the
 * display.
 *
 * - Step n: the pixels nearer the centre than n half pixels show the new time.
 * - The pixels from there to two half pixels further out are lit: the ring.
 * - The pixels beyond the ring still show the previous time.
 * - The step after the ring has passed the corners ends it, on the new time.
 */
TEST(AnimationRippleTest, LeavesTheNewTimeInsideARingThatTravelsOut) {
  AnimationRipple ripple;
  ripple.Init();

  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};
  ASSERT_TRUE(ripple.SetTime(10u, 40u).IsOk()) << "a valid time must start the ripple";

  unsigned step{0u};
  while ((step * step) <= LargestDistanceSquared()) {
    ripple.Task();
    ASSERT_EQ(ripple.GetState(), Animation::StateType::kSetTime)
        << "step " << step << " must leave the ring on the display";
    PixelBufferType const now{ReadPixels()};
    unsigned const inner{step * step};
    unsigned const outer{(step + 2u) * (step + 2u)};
    for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
      unsigned const distance{DistanceSquared(index)};
      if (distance < inner) {
        EXPECT_EQ(IsLit(now, index), IsLit(target, index))
            << "step " << step << ", pixel " << +index << " inside must show the new time";
      } else if (distance < outer) {
        EXPECT_TRUE(IsLit(now, index))
            << "step " << step << ", pixel " << +index << " of the ring must be lit";
      } else {
        EXPECT_EQ(IsLit(now, index), IsLit(previous, index))
            << "step " << step << ", pixel " << +index << " outside must show the previous time";
      }
    }
    step++;
  }

  ripple.Task();
  EXPECT_EQ(ripple.GetState(), Animation::StateType::kIdle)
      << "the step after the ring has left must end it";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "the ripple must end on the new time";
}

/*!
 * Test that Animations runs the ripple, as animation of its own, to the new time.
 */
TEST(AnimationRippleTest, RunsAsAnAnimationToTheNewTime) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  (void)DrawClockFace(10u, 35u);

  animations.SetAnimation(Animations::AnimationIdType::kRipple);
  animations.SetTime(10u, 40u);
  EXPECT_GT(RunAnimationToItsEnd(), 1) << "the ripple must take more than one step";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "and end on the new time";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that the ripple refuses a time it cannot show, and that a time it is given while it runs is
 * the one it ends on. Animations does not pass a time on to a running animation, so the case
 * drives the ripple itself.
 *
 * - A step while idle: nothing drawn.
 * - An invalid time: kInvalidTime, and the ripple stays idle.
 * - A newer time while it runs: kBusy, and it ends on the newer time all the same.
 */
TEST(AnimationRippleTest, RefusesAnInvalidTimeAndEndsOnTheNewest) {
  AnimationRipple ripple;
  ripple.Init();

  StartFromADefaultDisplay();
  PixelBufferType const newest{DrawClockFace(10u, 45u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};

  ripple.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), previous)) << "an idle ripple must draw nothing";

  EXPECT_EQ(ripple.SetTime(24u, 0u), ClockError::kInvalidTime) << "hour 24 must be refused";
  EXPECT_EQ(ripple.GetState(), Animation::StateType::kIdle) << "and the ripple must stay idle";

  EXPECT_TRUE(ripple.SetTime(10u, 40u).IsOk()) << "a valid time must start the ripple";
  ripple.Task();
  EXPECT_EQ(ripple.SetTime(10u, 45u), AnimationError::kBusy)
      << "a time given while it runs must be answered as busy";

  int steps{0};
  while ((ripple.GetState() != Animation::StateType::kIdle) &&
         (steps < static_cast<int>(PIXELS_NUMBER_OF_PIXELS))) {
    ripple.Task();
    steps++;
  }
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), newest)) << "the ripple must end on the newest time";
}

}  // namespace
