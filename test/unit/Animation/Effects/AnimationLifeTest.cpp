// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the previous time lives on by the rules of the Game of Life and the new one fades in.

#include "AnimationLife.h"

#include <gtest/gtest.h>

#include <vector>

#include "Animation.h"
#include "test/support/clock_face.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that three in a row turn upright and back, as a blinker does for ever, and that the fade
 * begins after the twelfth generation: the thirteenth step leaves the blinker as it stands.
 */
TEST(AnimationLifeTest, TurnsABlinkerForTwelveGenerations) {
  AnimationLife life;
  life.Init();
  StartFromADefaultDisplay();
  DrawRows(4u, {".....#.....", ".....#.....", ".....#....."});
  PictureType const upright{ReadPicture()};
  ASSERT_TRUE(life.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(life, 13)};

  EXPECT_EQ(RowsFrom(steps[0], 4), (PictureType{"...........", "....###....", "...........",
                                                "...........", "...........", "..........."}));
  EXPECT_EQ(steps[1], upright);
  EXPECT_EQ(steps[11], upright);
  EXPECT_EQ(steps[12][5], ".....#.....") << "the blinker must no longer turn";
}

/*!
 * Test that a full square loses its middle, whose pixels have more than three neighbours, keeps its
 * corners, which have three, and grows a pixel on each side.
 */
TEST(AnimationLifeTest, LetsAPixelDieAmongTooManyNeighbours) {
  AnimationLife life;
  life.Init();
  StartFromADefaultDisplay();
  DrawRows(3u, {"....###....", "....###....", "....###...."});
  ASSERT_TRUE(life.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(life, 1)};

  EXPECT_EQ(
      PictureType(steps[0].begin() + 2, steps[0].begin() + 7),
      (PictureType{".....#.....", "....#.#....", "...#...#...", "....#.#....", ".....#....."}));
}

/*!
 * Test that three pixels along an edge give two across it, rather than a third that comes in at the
 * opposite edge: along the first column, and along the top row.
 */
TEST(AnimationLifeTest, TakesWhatLiesBeyondTheEdgeAsDark) {
  AnimationLife life;
  life.Init();
  StartFromADefaultDisplay();
  DrawRows(0u, {"......###..", "...........", "...........", "...........", "#..........",
                "#..........", "#.........."});
  ASSERT_TRUE(life.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(life, 1)};

  EXPECT_EQ(steps[0], (PictureType{".......#...", ".......#...", "...........", "...........",
                                   "...........", "##.........", "...........", "...........",
                                   "...........", "..........."}));
}

/*!
 * Test that a tub, four pixels around a dark one that never change, ends the generations with the
 * first, and that the new time then fades in while the tub fades out, 16 steps to the end.
 */
TEST(AnimationLifeTest, FadesToTheNewTimeOnceNothingChanges) {
  AnimationLife life;
  life.Init();
  StartFromADefaultDisplay();
  DrawRows(4u, {".....#.....", "....#.#....", ".....#....."});
  PictureType const tub{ReadPicture()};
  ASSERT_TRUE(life.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(life, 9)};

  EXPECT_EQ(steps[0], tub);
  EXPECT_EQ(steps[8], (PictureType{"##.###.....", "...........", "...........", "...........",
                                   ".....#.....", "....#.#....", ".....#.....", "...........",
                                   ".....####..", "........###"}))
      << "both must be lit halfway through the fade";

  static_cast<void>(TakeSteps(life, 7));
  EXPECT_EQ(life.GetState(), Animation::StateType::kSetTime);
  life.Task();
  EXPECT_EQ(ReadPicture(), TenOClock());
  EXPECT_EQ(life.GetState(), Animation::StateType::kIdle);
}

}  // namespace
