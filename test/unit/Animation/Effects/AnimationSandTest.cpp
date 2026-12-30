// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the previous time trickles into a heap and the new one rises out of it.

#include "AnimationSand.h"

#include <gtest/gtest.h>

#include <vector>

#include "Animation.h"
#include "test/support/clock_face.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that grains with room below fall straight down by a row in a step, those on top of each
 * other together, until the lowest lies on the ground.
 */
TEST(AnimationSandTest, DropsEveryGrainARowAStep) {
  AnimationSand sand;
  sand.Init();
  StartFromADefaultDisplay();
  DrawRows(6u, {".....#.....", ".....#....."});
  ASSERT_TRUE(sand.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(sand, 2)};

  EXPECT_EQ(RowsFrom(steps[0], 6),
            (PictureType{"...........", ".....#.....", ".....#.....", "..........."}));
  EXPECT_EQ(RowsFrom(steps[1], 6),
            (PictureType{"...........", "...........", ".....#.....", ".....#....."}));
}

/*!
 * Test that a grain on top of another slides off it: to the left in a column counted even from 0,
 * to the right in an odd one, and in the first column, which has no left, to the right.
 */
TEST(AnimationSandTest, LetsAGrainOnAnotherSlideToTheSide) {
  AnimationSand sand;
  sand.Init();
  StartFromADefaultDisplay();
  DrawRows(8u, {"#...#..#...", "#...#..#..."});
  ASSERT_TRUE(sand.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(sand, 1)};

  EXPECT_EQ(RowsFrom(steps[0], 8), (PictureType{"...........", "##.##..##.."}));
}

/*!
 * Test that a grain whose first side is taken slides to the other, and that one with both sides
 * taken stays on top, as one beside the edge does: the last column has no right.
 *
 * - Column 2, its left taken: to the right.
 * - Column 6, both sides taken: it stays.
 * - Column 10, its left taken and no right: it stays, rather than coming in at the other end.
 */
TEST(AnimationSandTest, SlidesToTheOtherSideWhereTheFirstIsTaken) {
  AnimationSand sand;
  sand.Init();
  StartFromADefaultDisplay();
  DrawRows(8u, {"..#...#...#", ".##..###.##"});
  ASSERT_TRUE(sand.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(sand, 1)};

  EXPECT_EQ(RowsFrom(steps[0], 8), (PictureType{"......#...#", ".###.###.##"}));
}

/*!
 * Test that on a dark display, with no grain to fall, the first step shows the letters of the new
 * time as a heap, that the next lifts those not in place, and that all are in place after ten.
 */
TEST(AnimationSandTest, LetsTheNewTimeRiseOutOfAHeap) {
  AnimationSand sand;
  sand.Init();
  StartFromADefaultDisplay();

  ASSERT_TRUE(sand.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(sand, 10)};

  EXPECT_EQ(RowsFrom(steps[0], 7), (PictureType{"...........", ".....#..#..", "##.########"}));
  EXPECT_EQ(RowsFrom(steps[1], 7), (PictureType{".....#.....", "##.######..", "........###"}));
  EXPECT_EQ(steps[9], TenOClock());
  EXPECT_EQ(sand.GetState(), Animation::StateType::kSetTime);

  sand.Task();
  EXPECT_EQ(ReadPicture(), TenOClock());
  EXPECT_EQ(sand.GetState(), Animation::StateType::kIdle);
}

}  // namespace
