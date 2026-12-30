// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the radar's beam turns once clockwise and leaves the new time behind its fading trail.

#include "AnimationRadar.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <algorithm>
#include <vector>

#include "Animation.h"
#include "AnimationError.h"
#include "Animations.h"
#include "ClockError.h"
#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Animation/Effects/AnimationRadarFixture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the beam meets the pixels in the order of their angle, clockwise from the top, and all
 * of them within one turn of 64 steps, on a dark display, where the step that first lights a pixel
 * is the one the beam arrives in.
 */
TEST_F(AnimationRadarTest, TurnsClockwiseFromTheTopOverEveryPixel) {
  StartFromADefaultDisplay();
  Display::GetInstance().Clear();

  std::vector<int> const arrivals{ArrivalsClockwise(RunTo(10u, 0u))};

  EXPECT_EQ(arrivals.front(), 0) << "the beam must start at the top";
  EXPECT_TRUE(std::is_sorted(arrivals.begin(), arrivals.end())) << "and turn clockwise";
  EXPECT_LT(arrivals.back(), 64) << "and reach the last pixel within the turn";
}

/*!
 * Test that a pixel of neither time, the letter between ES and IST, stays dark until the beam
 * reaches it in step 57, is lit in full for its 4 steps, fades for 16 and is dark again.
 */
TEST_F(AnimationRadarTest, DrawsABeamWithAFadingTrail) {
  StartFromADefaultDisplay();
  int const full{Level(DrawClockFace(3u, 0u), Display::ColumnAndRowToIndex(0u, 0u))};

  LevelsType const levels{LevelsOf(RunTo(10u, 0u), Display::ColumnAndRowToIndex(2u, 0u))};

  EXPECT_EQ(Between(levels, 0, 57), LevelsType(57u, 0)) << "ahead of the beam";
  EXPECT_EQ(Between(levels, 57, 61), LevelsType(4u, full)) << "under the beam";
  EXPECT_LT(levels[61], full) << "the trail must be dimmer than the beam";
  EXPECT_TRUE(IsFadingButLit(Between(levels, 61, 77))) << "in the trail";
  EXPECT_EQ(Between(levels, 77, 84), LevelsType(7u, 0)) << "behind the trail";
}

/*!
 * Test that a letter of the previous time alone, the first of DREI, stands until the beam reaches
 * it in step 43 and has gone out once the trail has passed.
 */
TEST_F(AnimationRadarTest, KeepsThePreviousTimeAheadOfTheBeam) {
  StartFromADefaultDisplay();
  uint8_t const letter{Display::ColumnAndRowToIndex(1u, 6u)};
  int const full{Level(DrawClockFace(3u, 0u), letter)};
  ASSERT_GT(full, 0) << "the letter must be one of three o'clock";

  LevelsType const levels{LevelsOf(RunTo(10u, 0u), letter)};

  EXPECT_EQ(Between(levels, 0, 47), LevelsType(47u, full)) << "ahead of the beam and under it";
  EXPECT_LT(levels[47], full) << "the trail must follow the beam";
  EXPECT_EQ(Between(levels, 63, 84), LevelsType(21u, 0)) << "behind the trail";
}

/*!
 * Test that a letter of the new time alone, the first of ZEHN, is dark until the beam reaches it
 * in step 32 and stays lit in full from then on, without fading in the trail.
 */
TEST_F(AnimationRadarTest, LeavesTheLettersOfTheNewTimeLit) {
  StartFromADefaultDisplay();
  uint8_t const letter{Display::ColumnAndRowToIndex(5u, 8u)};
  int const full{Level(DrawClockFace(10u, 0u), letter)};
  ASSERT_GT(full, 0) << "the letter must be one of ten o'clock";
  (void)DrawClockFace(3u, 0u);

  LevelsType const levels{LevelsOf(RunTo(10u, 0u), letter)};

  EXPECT_EQ(Between(levels, 0, 32), LevelsType(32u, 0)) << "ahead of the beam";
  EXPECT_EQ(Between(levels, 32, 84), LevelsType(52u, full)) << "from the beam on";
}

/*!
 * Test that Animations runs the radar, a step per direction, the beam and the trail to catch up
 * and one to end it, to the new time.
 */
TEST_F(AnimationRadarTest, RunsAsAnAnimationToTheNewTime) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  (void)DrawClockFace(10u, 35u);

  animations.SetAnimation(Animations::AnimationIdType::kRadar);
  animations.SetTime(10u, 40u);
  EXPECT_EQ(RunAnimationToItsEnd(), 85) << "the radar must take a turn, its trail and an end";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "and end on the new time";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that a step of a radar that was given no time draws nothing.
 */
TEST_F(AnimationRadarTest, DrawsNothingWhileIdle) {
  AnimationRadar radar;
  radar.Init();
  StartFromADefaultDisplay();
  PixelBufferType const previous{DrawClockFace(10u, 35u)};

  radar.Task();

  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), previous));
}

/*!
 * Test that an hour past the last one is refused, and that the radar is not started by it.
 */
TEST_F(AnimationRadarTest, RefusesAnInvalidTime) {
  AnimationRadar radar;
  radar.Init();

  EXPECT_EQ(radar.SetTime(24u, 0u), ClockError::kInvalidTime);
  EXPECT_EQ(radar.GetState(), Animation::StateType::kIdle) << "the radar must stay idle";
}

/*!
 * Test that a time given while the radar runs is answered as busy and is the one it ends on.
 * Animations does not pass a time on to a running animation, so the case drives the radar itself.
 */
TEST_F(AnimationRadarTest, EndsOnATimeGivenWhileItRuns) {
  AnimationRadar radar;
  radar.Init();
  StartFromADefaultDisplay();
  PixelBufferType const newest{DrawClockFace(10u, 45u)};
  (void)DrawClockFace(10u, 35u);
  ASSERT_TRUE(radar.SetTime(10u, 40u).IsOk()) << "a valid time must start the radar";
  radar.Task();

  EXPECT_EQ(radar.SetTime(10u, 45u), AnimationError::kBusy);
  RunToTheEnd(radar);

  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), newest)) << "the radar must end on the newest time";
}

}  // namespace
