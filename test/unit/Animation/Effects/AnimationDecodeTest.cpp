// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That letters flicker until those of the new time lock in.

#include "AnimationDecode.h"

#include <gtest/gtest.h>

#include <vector>

#include "Animation.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Animation/Effects/AnimationDecodeFixture.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the first step takes the previous time off a display that was lit whole and leaves some
 * pixels lit, about one in eight of the 110, and that the next one lights others.
 */
TEST_F(AnimationDecodeTest, FlickersOnAnotherChoiceOfPixelsEachStep) {
  AnimationDecode decode;
  decode.Init();
  StartFromADefaultDisplay();
  DrawRows(0u, PictureType(10u, "###########"));
  ASSERT_TRUE(decode.SetTime(10u, 0u).IsOk());

  std::vector<PictureType> const steps{TakeSteps(decode, 2)};

  EXPECT_GE(CountLit(steps[0]), 8);
  EXPECT_LE(CountLit(steps[0]), 20);
  EXPECT_NE(steps[0], steps[1]);
}

/*!
 * Test that the letters of the new time lock in from the top left, one every two steps, and stay
 * lit: of 24 steps the first letter of ES IST is lit on the last 22 at the least, both of ES on the
 * last 20 and all five on the last 14, but not from the first step on.
 */
TEST_F(AnimationDecodeTest, LocksALetterInEveryTwoSteps) {
  AnimationDecode decode;
  decode.Init();
  StartFromADefaultDisplay();
  ASSERT_TRUE(decode.SetTime(10u, 0u).IsOk());

  PictureType const top{RowOf(TakeSteps(decode, 24), 0u)};

  EXPECT_GE(CountLastShowing(top, "#.........."), 22);
  EXPECT_GE(CountLastShowing(top, "##........."), 20);
  EXPECT_GE(CountLastShowing(top, "##.###....."), 14);
  EXPECT_LT(CountLastShowing(top, "##.###....."), 17);
}

/*!
 * Test that the run ends on the new time alone, without a flickering pixel, with the step the
 * twelfth and last letter locks in at, the twenty-fifth.
 */
TEST_F(AnimationDecodeTest, EndsOnceTheLastLetterHasLockedIn) {
  AnimationDecode decode;
  decode.Init();
  StartFromADefaultDisplay();

  ASSERT_TRUE(decode.SetTime(10u, 0u).IsOk());

  static_cast<void>(TakeSteps(decode, 24));
  EXPECT_EQ(decode.GetState(), Animation::StateType::kSetTime);

  decode.Task();
  EXPECT_EQ(ReadPicture(), TenOClock());
  EXPECT_EQ(decode.GetState(), Animation::StateType::kIdle);
}

}  // namespace
