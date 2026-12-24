// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the crossfade fades the letters that go out while those that come fade in.

#include "AnimationCrossfade.h"

#include <gtest/gtest.h>

#include "Animation.h"
#include "AnimationError.h"
#include "Animations.h"
#include "ClockError.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Animation/Effects/AnimationCrossfadeFixture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the crossfade changes the letters that go and those that come at once, and keeps
 * those the two times share at full brightness.
 *
 * - Half way: the letters that stay at full, those that go and those that come both dimmed.
 * - The rest of the one fade ends it, on the new time as the clock draws it.
 */
TEST_F(AnimationCrossfadeTest, FadesWhatGoesOutWhileWhatComesFadesIn) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  /*
   * Twenty to eleven against twenty-five to: in every wording some words stay, some go and
   * some come.
   * The target first, as drawing a face leaves it on the display, and the crossfade starts from
   * the previous one.
   */
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  FacesType const faces{DrawClockFace(10u, 35u), target};
  ChangeType const change{CountChange(faces)};
  ASSERT_TRUE((change.staying != 0u) && (change.going != 0u) && (change.coming != 0u))
      << "the two times must share letters and each have letters of its own";

  animations.SetAnimation(Animations::AnimationIdType::kCrossfade);
  animations.SetTime(10u, 40u);

  RunSteps(kSteps / 2);
  StandType const stand{ReadStand(faces)};
  EXPECT_EQ(stand.Count(KindType::kStaying, LevelType::kFull), change.staying)
      << "the letters both times share must stay at full brightness";
  EXPECT_EQ(stand.Count(KindType::kGoing, LevelType::kDimmed), change.going)
      << "the letters that go must be dimmed half way";
  EXPECT_EQ(stand.Count(KindType::kComing, LevelType::kDimmed), change.coming)
      << "the letters that come must be dimmed half way, not wait for those that go";

  EXPECT_EQ(RunAnimationToItsEnd(), kSteps / 2) << "the rest of one fade must end it";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "the crossfade must end on the new time";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that a time that only adds words fades them in over the whole fade, and that one with
 * the words on the display ends on the first step.
 *
 * - Only words that come: the first step lights them dimmed, and the fade takes all its steps.
 * - The same words again: the first step ends it, with the display as it was.
 */
TEST_F(AnimationCrossfadeTest, FadesInWhatComesAloneAndEndsWithNothingToChange) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  // Half past ten against twenty-five to eleven: the later one adds words and drops none.
  PixelBufferType const later{DrawClockFace(10u, 35u)};
  FacesType const adding_faces{DrawClockFace(10u, 30u), later};
  ChangeType const adding{CountChange(adding_faces)};
  ASSERT_TRUE((adding.going == 0u) && (adding.coming != 0u))
      << "the later time must only add letters";

  animations.SetAnimation(Animations::AnimationIdType::kCrossfade);
  animations.SetTime(10u, 35u);
  RunSteps(1);
  EXPECT_EQ(ReadStand(adding_faces).Count(KindType::kComing, LevelType::kDimmed), adding.coming)
      << "with nothing to take away, the first step must light what comes";
  EXPECT_EQ(RunAnimationToItsEnd(), kSteps - 1) << "what comes alone must take the whole fade";

  animations.SetTime(10u, 35u);
  EXPECT_EQ(RunAnimationToItsEnd(), 1) << "with nothing to change, the first step must end it";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), later)) << "and leave the time as it was";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that the crossfade refuses a time it cannot show, and that a time it is given while it
 * runs is the one it ends on. Animations does not pass a time on to a running animation, so the
 * case drives the crossfade itself.
 *
 * - A step while idle: nothing drawn.
 * - An invalid time: kInvalidTime, and the crossfade stays idle.
 * - A newer time while it runs: kBusy, and it ends on the newer time all the same.
 */
TEST_F(AnimationCrossfadeTest, RefusesAnInvalidTimeAndEndsOnTheNewest) {
  AnimationCrossfade crossfade;
  crossfade.Init();

  StartFromADefaultDisplay();
  PixelBufferType const newest{DrawClockFace(10u, 45u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};

  crossfade.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), previous)) << "an idle crossfade must draw nothing";

  EXPECT_EQ(crossfade.SetTime(24u, 0u), ClockError::kInvalidTime) << "hour 24 must be refused";
  EXPECT_EQ(crossfade.GetState(), Animation::StateType::kIdle)
      << "and the crossfade must stay idle";

  EXPECT_TRUE(crossfade.SetTime(10u, 40u).IsOk()) << "a valid time must start the crossfade";
  crossfade.Task();
  EXPECT_EQ(crossfade.SetTime(10u, 45u), AnimationError::kBusy)
      << "a time given while it runs must be answered as busy";

  int steps{0};
  while ((crossfade.GetState() != Animation::StateType::kIdle) && (steps < (2 * kSteps))) {
    crossfade.Task();
    steps++;
  }
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), newest)) << "the crossfade must end on the newest time";
}

}  // namespace
