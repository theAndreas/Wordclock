// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the rows slide in opposite directions and bring the new time.

#include "AnimationBlinds.h"

#include <gtest/gtest.h>

#include <vector>

#include "Animation.h"
#include "test/support/clock_face.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that a row counted even from 0 slides to the left, a column a step, and that ZEHN, the word
 * of the new time in it, comes in behind from the right.
 */
TEST(AnimationBlindsTest, SlidesAnEvenRowToTheLeft) {
  AnimationBlinds blinds;
  blinds.Init();
  StartFromADefaultDisplay();
  DrawRows(8u, {"###........"});
  ASSERT_TRUE(blinds.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(blinds, 11)};

  EXPECT_EQ(RowOf(steps, 8u),
            (PictureType{"##.........", "#..........", "...........", "...........", "...........",
                         "..........#", ".........##", "........###", ".......####", "......####.",
                         ".....####.."}));
}

/*!
 * Test that a row counted odd from 0 slides to the right, and that UHR, the word of the new time in
 * it, comes in behind from the left.
 */
TEST(AnimationBlindsTest, SlidesAnOddRowToTheRight) {
  AnimationBlinds blinds;
  blinds.Init();
  StartFromADefaultDisplay();
  DrawRows(9u, {"......###.."});
  ASSERT_TRUE(blinds.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(blinds, 11)};

  EXPECT_EQ(RowOf(steps, 9u),
            (PictureType{"#......###.", "##......###", "###......##", ".###......#", "..###......",
                         "...###.....", "....###....", ".....###...", "......###..", ".......###.",
                         "........###"}));
}

/*!
 * Test that the new time is whole after a step per column, and that the next step ends the run.
 */
TEST(AnimationBlindsTest, EndsAStepAfterTheNewTimeIsInPlace) {
  AnimationBlinds blinds;
  blinds.Init();
  StartFromADefaultDisplay();
  DrawRows(4u, {"###########", "###########"});
  ASSERT_TRUE(blinds.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(blinds, 11)};
  EXPECT_EQ(steps.back(), TenOClock());
  EXPECT_EQ(blinds.GetState(), Animation::StateType::kSetTime);

  blinds.Task();
  EXPECT_EQ(ReadPicture(), TenOClock());
  EXPECT_EQ(blinds.GetState(), Animation::StateType::kIdle);
}

}  // namespace
