// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the reading animation takes the old words away and brings the new ones in reading order.

#include "AnimationReading.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <cstddef>
#include <vector>

#include "Animation.h"
#include "AnimationError.h"
#include "Animations.h"
#include "ClockError.h"
#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Animation/Effects/AnimationReadingFixture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the old words go a word a step from the top left, and that the new ones then come a
 * word a step the same way, the words that both times share among them.
 *
 * - A step while old words are left: the first of them in reading order goes out whole.
 * - A step after the last one went: the first new word comes in whole, then one more a step.
 * - The step after the last new word ends it, on the new time.
 */
TEST_F(AnimationReadingTest, TakesTheOldWordsAwayAndBringsTheNewOnesInReadingOrder) {
  AnimationReading reading;
  reading.Init();

  StartFromADefaultDisplay();
  PixelBufferType const target_pixels{DrawClockFace(10u, 40u)};
  LitType const target{ToLit(target_pixels)};
  LitType const previous{ToLit(DrawClockFace(10u, 35u))};
  ASSERT_TRUE(reading.SetTime(10u, 40u).IsOk()) << "a valid time must start the reading";

  LitType expected{previous};
  for (WordType const& word : ReadingOrder(previous)) {
    reading.Task();
    Write(expected, word, false);
    EXPECT_EQ(ToLit(ReadPixels()), expected)
        << "the old word at " << unsigned{word.start} << " must go next, the others stay";
    EXPECT_EQ(reading.GetState(), Animation::StateType::kClearTime) << "while old words go";
  }

  expected = LitType{};
  for (WordType const& word : ReadingOrder(target)) {
    reading.Task();
    Write(expected, word, true);
    EXPECT_EQ(ToLit(ReadPixels()), expected)
        << "the new word at " << unsigned{word.start} << " must come next, after those before";
    EXPECT_EQ(reading.GetState(), Animation::StateType::kSetTime) << "while new words come";
  }

  reading.Task();
  EXPECT_EQ(reading.GetState(), Animation::StateType::kIdle)
      << "the step after the last new word must end it";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target_pixels))
      << "the reading must end on the new time";
}

/*!
 * Test that on a dark display the first step brings the first new word already, rather than a
 * step with nothing to take away.
 */
TEST_F(AnimationReadingTest, BringsTheFirstWordAtOnceOnADarkDisplay) {
  AnimationReading reading;
  reading.Init();

  StartFromADefaultDisplay();
  LitType const target{ToLit(DrawClockFace(10u, 40u))};
  Display::GetInstance().Clear();
  ASSERT_TRUE(reading.SetTime(10u, 40u).IsOk()) << "a valid time must start the reading";

  reading.Task();
  LitType expected{};
  Write(expected, ReadingOrder(target).front(), true);
  EXPECT_EQ(ToLit(ReadPixels()), expected) << "the first step must bring the first new word";
}

/*!
 * Test that Animations runs the reading, a step per old word and one per new word, to the new
 * time.
 */
TEST_F(AnimationReadingTest, RunsAsAnAnimationToTheNewTime) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};
  std::size_t const words{ReadingOrder(ToLit(previous)).size() +
                          ReadingOrder(ToLit(target)).size()};

  animations.SetAnimation(Animations::AnimationIdType::kReading);
  animations.SetTime(10u, 40u);
  EXPECT_EQ(RunAnimationToItsEnd(), static_cast<int>(words) + 1)
      << "the reading must take a step per word and then end";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "and end on the new time";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that the reading refuses a time it cannot show, and that a time it is given while it runs
 * is the one it ends on. Animations does not pass a time on to a running animation, so the case
 * drives the reading itself.
 *
 * - A step while idle: nothing drawn.
 * - An invalid time: kInvalidTime, and the reading stays idle.
 * - A newer time while it runs: kBusy, and it ends on the newer time all the same.
 */
TEST_F(AnimationReadingTest, RefusesAnInvalidTimeAndEndsOnTheNewest) {
  AnimationReading reading;
  reading.Init();

  StartFromADefaultDisplay();
  PixelBufferType const newest{DrawClockFace(10u, 45u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};

  reading.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), previous)) << "an idle reading must draw nothing";

  EXPECT_EQ(reading.SetTime(24u, 0u), ClockError::kInvalidTime) << "hour 24 must be refused";
  EXPECT_EQ(reading.GetState(), Animation::StateType::kIdle) << "and the reading must stay idle";

  EXPECT_TRUE(reading.SetTime(10u, 40u).IsOk()) << "a valid time must start the reading";
  reading.Task();
  EXPECT_EQ(reading.SetTime(10u, 45u), AnimationError::kBusy)
      << "a time given while it runs must be answered as busy";

  int steps{0};
  while ((reading.GetState() != Animation::StateType::kIdle) &&
         (steps < static_cast<int>(DISPLAY_NUMBER_OF_LEDS))) {
    reading.Task();
    steps++;
  }
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), newest)) << "the reading must end on the newest time";
}

}  // namespace
