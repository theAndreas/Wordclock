// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/AnimationTimeTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_ANIMATIONTIMEFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_ANIMATIONTIMEFIXTURE_H_

#include <gtest/gtest.h>

#include "Animation.h"
#include "AnimationBlinds.h"
#include "AnimationCurtain.h"
#include "AnimationDecode.h"
#include "AnimationLife.h"
#include "AnimationSand.h"
#include "AnimationSwarm.h"
#include "test/support/clock_face.h"

// The animations that take their time through Animation::TakeTime().
using TimedAnimationsType = testing::Types<AnimationCurtain, AnimationBlinds, AnimationSand,
                                           AnimationLife, AnimationDecode, AnimationSwarm>;

// An animation of its own, idle, and a display as a new clock starts it.
template <typename AnimationType>
class AnimationTimeTest : public testing::Test {
 protected:
  AnimationTimeTest() {
    animation_.Init();
    StartFromADefaultDisplay();
  }

  AnimationType& GetAnimation() { return animation_; }

  // Steps the animation until it is idle, which no run takes longer than a step per pixel for.
  void RunToTheEnd() {
    for (int step{0}; step < static_cast<int>(PIXELS_NUMBER_OF_PIXELS); step++) {
      animation_.Task();
    }
    EXPECT_EQ(animation_.GetState(), Animation::StateType::kIdle) << "the run must come to an end";
  }

 private:
  AnimationType animation_{};
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_ANIMATIONTIMEFIXTURE_H_
