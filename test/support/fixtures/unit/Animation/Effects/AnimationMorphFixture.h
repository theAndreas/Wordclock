// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/Effects/AnimationMorphTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONMORPHFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONMORPHFIXTURE_H_

#include "test/support/letter_stand.h"

// The two clock faces of a word change, and the letters of the display counted against them.
class AnimationMorphTest : public LetterStandTest {
 protected:
  // The steps of one half of the morph, its kStepsPerHalf.
  static constexpr int kStepsPerHalf{16};
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONMORPHFIXTURE_H_
