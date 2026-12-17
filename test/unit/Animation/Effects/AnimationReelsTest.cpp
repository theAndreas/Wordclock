// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the reels turn the columns down and stop them one after the other on the new time.

#include "AnimationReels.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include "Animation.h"
#include "AnimationError.h"
#include "Animations.h"
#include "ClockError.h"
#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Animation/Effects/AnimationReelsFixture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that every reel turns down from the first step, the previous time going round on it until
 * the new time comes in, and that the reels stop from left to right on the new time.
 *
 * - A reel that has not yet taken the new time: its column of the previous time, rolled down by a
 *   row a step.
 * - A reel past its stop step: its column of the new time, and it stays.
 * - The step after the last reel stopped ends it, on the new time.
 */
TEST_F(AnimationReelsTest, TurnsTheReelsAndStopsThemFromLeftToRight) {
  AnimationReels reels;
  reels.Init();

  StartFromADefaultDisplay();
  // The faces are read back by column below, so the pixels they return are not needed.
  static_cast<void>(DrawClockFace(10u, 40u));
  ColumnsType const target{ReadColumns()};
  PixelBufferType const target_pixels{ReadPixels()};
  static_cast<void>(DrawClockFace(10u, 35u));
  ColumnsType const previous{ReadColumns()};
  ASSERT_TRUE(reels.SetTime(10u, 40u).IsOk()) << "a valid time must start the reels";

  unsigned const last_stop{StopStep(DISPLAY_NUMBER_OF_COLUMNS - 1u)};
  for (unsigned step{1u}; step <= last_stop; step++) {
    reels.Task();
    ASSERT_EQ(reels.GetState(), Animation::StateType::kSetTime)
        << "step " << step << " must leave a reel turning or the last one just stopped";
    ColumnsType const now{ReadColumns()};
    for (unsigned column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      unsigned const start{column * AnimationReels::kStopDelay};
      if (step <= start) {
        EXPECT_EQ(now[column], RolledDown(previous[column], step))
            << "step " << step << ": reel " << column << " must turn the previous time";
      } else if (step >= StopStep(column)) {
        EXPECT_EQ(now[column], target[column])
            << "step " << step << ": reel " << column << " must have stopped on the new time";
      } else {
        // Taking in the new time: half of each, which the stop above checks once it is whole.
      }
    }
  }

  reels.Task();
  EXPECT_EQ(reels.GetState(), Animation::StateType::kIdle)
      << "the step after the last reel stopped must end it";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target_pixels)) << "the reels must end on the new time";
}

/*!
 * Test that Animations runs the reels, a step per row and the delays of the reels, to the new
 * time.
 */
TEST_F(AnimationReelsTest, RunsAsAnAnimationToTheNewTime) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  // The face the reels start from: only the end is compared.
  static_cast<void>(DrawClockFace(10u, 35u));

  animations.SetAnimation(Animations::AnimationIdType::kReels);
  animations.SetTime(10u, 40u);
  EXPECT_EQ(RunAnimationToItsEnd(), static_cast<int>(StopStep(DISPLAY_NUMBER_OF_COLUMNS - 1u)) + 1)
      << "the reels must stop the last column and then end";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "and end on the new time";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that the reels refuse a time they cannot show, and that a time they are given while they
 * turn is the one they end on. Animations does not pass a time on to a running animation, so the
 * case drives the reels themselves.
 *
 * - A step while idle: nothing drawn.
 * - An invalid time: kInvalidTime, and the reels stay idle.
 * - A newer time while they turn: kBusy, and they end on the newer time all the same.
 */
TEST_F(AnimationReelsTest, RefusesAnInvalidTimeAndEndsOnTheNewest) {
  AnimationReels reels;
  reels.Init();

  StartFromADefaultDisplay();
  PixelBufferType const newest{DrawClockFace(10u, 45u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};

  reels.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), previous)) << "idle reels must draw nothing";

  EXPECT_EQ(reels.SetTime(24u, 0u), ClockError::kInvalidTime) << "hour 24 must be refused";
  EXPECT_EQ(reels.GetState(), Animation::StateType::kIdle) << "and the reels must stay idle";

  EXPECT_TRUE(reels.SetTime(10u, 40u).IsOk()) << "a valid time must start the reels";
  reels.Task();
  EXPECT_EQ(reels.SetTime(10u, 45u), AnimationError::kBusy)
      << "a time given while they turn must be answered as busy";

  int steps{0};
  while ((reels.GetState() != Animation::StateType::kIdle) &&
         (steps < static_cast<int>(DISPLAY_NUMBER_OF_LEDS))) {
    reels.Task();
    steps++;
  }
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), newest)) << "the reels must end on the newest time";
}

}  // namespace
