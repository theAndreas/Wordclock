// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the curtain closes over the previous time and opens on the new one.

#include "AnimationCurtain.h"

#include <gtest/gtest.h>

#include <vector>

#include "Animation.h"
#include "test/support/clock_face.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the hems go a column a step to the middle, the previous time dark behind them, and then
 * back to the edges, in a row the new time has no word in.
 */
TEST(AnimationCurtainTest, ClosesToTheMiddleAndOpensAgain) {
  AnimationCurtain curtain;
  curtain.Init();
  StartFromADefaultDisplay();
  DrawRows(5u, {"....###...."});
  ASSERT_TRUE(curtain.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(curtain, 11)};

  EXPECT_EQ(RowOf(steps, 5u),
            (PictureType{"#...###...#", ".#..###..#.", "..#.###.#..", "...#####...", "....###....",
                         ".....#.....", "....#.#....", "...#...#...", "..#.....#..", ".#.......#.",
                         "#.........#"}));
}

/*!
 * Test that the row of ZEHN comes to light from the middle outwards, once the curtain opens in the
 * seventh step, and that the twelfth step ends on the new time without the hems.
 */
TEST(AnimationCurtainTest, UncoversTheNewTimeBetweenTheHems) {
  AnimationCurtain curtain;
  curtain.Init();
  StartFromADefaultDisplay();
  DrawRows(5u, {"....###...."});
  ASSERT_TRUE(curtain.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(curtain, 12)};

  EXPECT_EQ(RowsFrom(RowOf(steps, 8u), 6),
            (PictureType{"....###....", "...#.###...", "..#..####..", ".#...#####.", "#....####.#",
                         ".....####.."}));
  EXPECT_EQ(steps.back(), TenOClock());
  EXPECT_EQ(curtain.GetState(), Animation::StateType::kIdle);
}

}  // namespace
