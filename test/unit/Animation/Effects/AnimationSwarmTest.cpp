// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the lit letters glide to the places of the new time.

#include "AnimationSwarm.h"

#include <gtest/gtest.h>

#include <vector>

#include "Animation.h"
#include "test/support/clock_face.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that a single letter becomes all twelve of the new time, each halfway to its place after
 * half of the ten steps.
 */
TEST(AnimationSwarmTest, SplitsALetterWhereTheNewTimeHasMore) {
  AnimationSwarm swarm;
  swarm.Init();
  StartFromADefaultDisplay();
  DrawRows(5u, {".....#....."});
  ASSERT_TRUE(swarm.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(swarm, 5)};

  EXPECT_EQ(steps.back(), (PictureType{"...........", "...........", "...........", "...###.....",
                                       "...........", "...........", ".....##....", "......##...",
                                       "...........", "..........."}));
}

/*!
 * Test that of twenty-four letters each two neighbours go to one of the twelve places, in the order
 * from the top left, and are halfway there after half of the ten steps.
 */
TEST(AnimationSwarmTest, JoinsLettersWhereTheNewTimeHasFewer) {
  AnimationSwarm swarm;
  swarm.Init();
  StartFromADefaultDisplay();
  DrawRows(4u, {"###########", "###########", "##........."});
  ASSERT_TRUE(swarm.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(swarm, 5)};

  EXPECT_EQ(steps.back(), (PictureType{"...........", "...........", "###.####...", "...........",
                                       "...........", "...........", "..#######..", ".....#.####",
                                       "...........", "..........."}));
}

/*!
 * Test that a display that shows the new time already does not change on any of the ten steps, as
 * each letter goes to its own place, and that the tenth ends the run.
 */
TEST(AnimationSwarmTest, LeavesALetterThatIsInPlace) {
  AnimationSwarm swarm;
  swarm.Init();
  StartFromADefaultDisplay();
  DrawRows(0u, TenOClock());
  ASSERT_TRUE(swarm.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(swarm, 9)};
  EXPECT_EQ(steps, std::vector<PictureType>(9u, TenOClock()));
  EXPECT_EQ(swarm.GetState(), Animation::StateType::kSetTime);

  swarm.Task();
  EXPECT_EQ(ReadPicture(), TenOClock());
  EXPECT_EQ(swarm.GetState(), Animation::StateType::kIdle);
}

/*!
 * Test that without a letter to move the first step shows the new time and ends the run.
 */
TEST(AnimationSwarmTest, EndsAtOnceOnADarkDisplay) {
  AnimationSwarm swarm;
  swarm.Init();
  StartFromADefaultDisplay();

  ASSERT_TRUE(swarm.SetTime(10u, 0u).IsOk());

  swarm.Task();

  EXPECT_EQ(ReadPicture(), TenOClock());
  EXPECT_EQ(swarm.GetState(), Animation::StateType::kIdle);
}

}  // namespace
