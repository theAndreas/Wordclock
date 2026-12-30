// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the animations that take their time through Animation::TakeTime() do alike with it.

#include <gtest/gtest.h>

#include "Animation.h"
#include "AnimationError.h"
#include "ClockError.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Animation/AnimationTimeFixture.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

TYPED_TEST_SUITE(AnimationTimeTest, TimedAnimationsType);

/*!
 * Test that a step of an animation that was given no time draws nothing.
 */
TYPED_TEST(AnimationTimeTest, DrawsNothingWhileIdle) {
  DrawRows(3u, {"#.#.#.#.#.#"});
  PictureType const previous{ReadPicture()};

  this->GetAnimation().Task();

  EXPECT_EQ(ReadPicture(), previous);
}

/*!
 * Test that an hour past the last one is refused, and that it does not start the animation.
 */
TYPED_TEST(AnimationTimeTest, RefusesAnInvalidTime) {
  EXPECT_EQ(this->GetAnimation().SetTime(24u, 0u), ClockError::kInvalidTime);
  EXPECT_EQ(this->GetAnimation().GetState(), Animation::StateType::kIdle);
}

/*!
 * Test that a time given while the animation runs is answered as busy and is the one it ends on.
 */
TYPED_TEST(AnimationTimeTest, EndsOnATimeGivenWhileItRuns) {
  DrawRows(3u, {"#.#.#.#.#.#"});
  ASSERT_TRUE(this->GetAnimation().SetTime(3u, 0u).IsOk());
  this->GetAnimation().Task();

  EXPECT_EQ(this->GetAnimation().SetTime(10u, 0u), AnimationError::kBusy);
  this->RunToTheEnd();

  EXPECT_EQ(ReadPicture(), TenOClock());
}

}  // namespace
