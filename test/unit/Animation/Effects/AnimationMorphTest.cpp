// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the morph keeps the letters two times share and fades only those that change.

#include "AnimationMorph.h"

#include <gtest/gtest.h>

#include "Animation.h"
#include "AnimationError.h"
#include "Animations.h"
#include "ClockError.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Animation/Effects/AnimationMorphFixture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the morph changes only the letters that differ: those the two times share stay lit
 * at full brightness the whole way, those that go dim out first, and those that come light up
 * after them.
 *
 * - Half way through the first half: the letters that stay at full, those that go dimmed and
 *   none of those that come lit.
 * - At the end of the first half: those that go dark.
 * - Half way through the second half: those that come dimmed, the others as before.
 * - At its end: the new time, as the clock draws it.
 */
TEST_F(AnimationMorphTest, KeepsWhatStaysAndFadesWhatChanges) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  /*
   * Twenty to eleven against twenty-five to: in every wording some words stay, some go and
   * some come.
   * The target first, as drawing a face leaves it on the display, and the morph starts from the
   * previous one.
   */
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  FacesType const faces{DrawClockFace(10u, 35u), target};
  ChangeType const change{CountChange(faces)};
  ASSERT_TRUE((change.staying != 0u) && (change.going != 0u) && (change.coming != 0u))
      << "the two times must share letters and each have letters of its own";

  animations.SetAnimation(Animations::AnimationIdType::kMorph);
  animations.SetTime(10u, 40u);

  RunSteps(kStepsPerHalf / 2);
  StandType stand{ReadStand(faces)};
  EXPECT_EQ(stand.Count(KindType::kStaying, LevelType::kFull), change.staying)
      << "the letters both times share must stay at full brightness";
  EXPECT_EQ(stand.Count(KindType::kGoing, LevelType::kDimmed), change.going)
      << "the letters that go must be dimmed half way";
  EXPECT_EQ(stand.Count(KindType::kComing, LevelType::kDark), change.coming)
      << "the letters that come must wait for them";

  RunSteps(kStepsPerHalf / 2);
  stand = ReadStand(faces);
  EXPECT_EQ(stand.Count(KindType::kGoing, LevelType::kDark), change.going)
      << "the letters that go must be dark after the half";
  EXPECT_EQ(stand.Count(KindType::kComing, LevelType::kDark), change.coming)
      << "and those that come must not have started";

  RunSteps(kStepsPerHalf / 2);
  stand = ReadStand(faces);
  EXPECT_EQ(stand.Count(KindType::kStaying, LevelType::kFull), change.staying)
      << "the letters both times share must still be at full brightness";
  EXPECT_EQ(stand.Count(KindType::kGoing, LevelType::kDark), change.going)
      << "the letters that went must stay dark";
  EXPECT_EQ(stand.Count(KindType::kComing, LevelType::kDimmed), change.coming)
      << "the letters that come must be dimmed half way";

  RunAnimationToItsEnd();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "the morph must end on the new time";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that a half with no letter to change is passed over: a time that only adds words would
 * otherwise stand still for a whole half before anything happened, and one that only drops
 * words would wait a half after it.
 *
 * - Only words that come: the first step already lights them.
 * - Only words that go: the step after the first half ends the animation.
 */
TEST_F(AnimationMorphTest, PassesOverAHalfWithNothingToChange) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  // Half past ten against twenty-five to eleven: the later one adds words and drops none.
  PixelBufferType const later{DrawClockFace(10u, 35u)};
  PixelBufferType const earlier{DrawClockFace(10u, 30u)};
  FacesType const adding_faces{earlier, later};
  ChangeType const adding{CountChange(adding_faces)};
  ASSERT_TRUE((adding.going == 0u) && (adding.coming != 0u))
      << "the later time must only add letters";

  animations.SetAnimation(Animations::AnimationIdType::kMorph);
  animations.SetTime(10u, 35u);
  RunSteps(1);
  EXPECT_EQ(ReadStand(adding_faces).Count(KindType::kComing, LevelType::kDimmed), adding.coming)
      << "with nothing to take away, the first step must light what comes";
  RunAnimationToItsEnd();

  // And back: the earlier time only drops the words the later one added.
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), later)) << "the morph must end on the later time";
  animations.SetTime(10u, 30u);
  EXPECT_EQ(RunAnimationToItsEnd(), kStepsPerHalf + 1)
      << "with nothing to light, the step after the first half must end it";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), earlier)) << "the morph must end on the earlier time";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that the morph refuses a time it cannot show, and that a time it is given while it runs
 * is the one it ends on. Animations does not pass a time on to a running animation, so the case
 * drives the morph itself.
 *
 * - A step while idle: nothing drawn.
 * - An invalid time: kInvalidTime, and the morph stays idle.
 * - A newer time while it runs: kBusy, and it ends on the newer time all the same.
 */
TEST_F(AnimationMorphTest, RefusesAnInvalidTimeAndEndsOnTheNewest) {
  AnimationMorph morph;
  morph.Init();

  StartFromADefaultDisplay();
  PixelBufferType const newest{DrawClockFace(10u, 45u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};

  morph.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), previous)) << "an idle morph must draw nothing";

  EXPECT_EQ(morph.SetTime(24u, 0u), ClockError::kInvalidTime) << "hour 24 must be refused";
  EXPECT_EQ(morph.GetState(), Animation::StateType::kIdle) << "and the morph must stay idle";

  EXPECT_TRUE(morph.SetTime(10u, 40u).IsOk()) << "a valid time must start the morph";
  morph.Task();
  EXPECT_EQ(morph.SetTime(10u, 45u), AnimationError::kBusy)
      << "a time given while it runs must be answered as busy";

  int steps{0};
  while ((morph.GetState() != Animation::StateType::kIdle) && (steps < (4 * kStepsPerHalf))) {
    morph.Task();
    steps++;
  }
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), newest)) << "the morph must end on the newest time";
}

}  // namespace
