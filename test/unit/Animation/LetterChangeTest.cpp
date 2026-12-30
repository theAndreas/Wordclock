// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the letter change tells the letters that go and come from those that stay.

#include "LetterChange.h"

#include <gtest/gtest.h>

#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Animation/LetterChangeFixture.h"

namespace {

/*!
 * Test that the level of a step runs from dark at none to the brightness of the display at
 * kSteps, through the half at half of them.
 */
TEST_F(LetterChangeTest, TurnsTheStepsLitIntoALevel) {
  static_assert(LetterChange::ToLevel(0u) == 0u, "no step lit must be dark");
  static_assert(LetterChange::ToLevel(8u) == 127u, "half the steps must be half the brightness");
  static_assert(LetterChange::ToLevel(16u) == 255u, "every step must be full brightness");

  EXPECT_EQ(LetterChange::ToLevel(1u), 15u) << "one step must be a sixteenth, rounded down";
}

/*!
 * Test that a crossfade starts with what goes at full brightness and what comes dark, and has the
 * two swapped after its last step.
 */
TEST_F(LetterChangeTest, DimsWhatGoesAsWhatComesLightsUp) {
  static_assert(LetterChange::ToCrossfade(0u).going == 255u, "what goes must start in full");
  static_assert(LetterChange::ToCrossfade(0u).coming == 0u, "what comes must start dark");

  EXPECT_EQ(LetterChange::ToCrossfade(4u).going, 191u) << "twelve of sixteen steps left";
  EXPECT_EQ(LetterChange::ToCrossfade(4u).coming, 63u) << "four of sixteen steps taken";
  EXPECT_EQ(LetterChange::ToCrossfade(16u).going, 0u) << "what goes must end dark";
  EXPECT_EQ(LetterChange::ToCrossfade(16u).coming, 255u) << "what comes must end in full";
}

/*!
 * Test that the letters that go take the level of those that go, the letters that come that of
 * those that come, and the letters the two times share are not written.
 *
 * - Half way: the letters that go and those that come dimmed, those that stay at full.
 * - Dark for those that go and full for those that come: the new time as the clock draws it.
 */
TEST_F(LetterChangeTest, SetsTheLevelsOfWhatGoesAndWhatComes) {
  LetterChange letter_change;

  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  FacesType const faces{DrawClockFace(10u, 35u), target};
  ChangeType const change{CountChange(faces)};
  letter_change.TakeFromDisplay();
  ClockWords::WordsListType const words{WordsAt(10u, 40u).GetWordsList()};
  uint8_t const half{LetterChange::ToLevel(LetterChange::kSteps / 2u)};
  uint8_t const full{LetterChange::ToLevel(LetterChange::kSteps)};

  LetterChange::ChangesType const changes{letter_change.SetLevels(words, {half, half})};
  EXPECT_TRUE(changes.is_any_going) << "a letter of twenty-five to must go";
  EXPECT_TRUE(changes.is_any_coming) << "a letter of twenty to must come";
  StandType const stand{ReadStand(faces)};
  EXPECT_EQ(stand.Count(KindType::kStaying, LevelType::kFull), change.staying)
      << "the letters both times share must not be written";
  EXPECT_EQ(stand.Count(KindType::kGoing, LevelType::kDimmed), change.going)
      << "the letters that go must take their level";
  EXPECT_EQ(stand.Count(KindType::kComing, LevelType::kDimmed), change.coming)
      << "the letters that come must take theirs";

  static_cast<void>(letter_change.SetLevels(words, {0u, full}));
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target))
      << "the ends of both fades must be the new time";
}

/*!
 * Test that with the words the display shows no letter goes or comes, and nothing is written.
 */
TEST_F(LetterChangeTest, WritesNothingWithoutAChange) {
  LetterChange letter_change;

  StartFromADefaultDisplay();
  PixelBufferType const face{DrawClockFace(10u, 35u)};
  letter_change.TakeFromDisplay();

  LetterChange::ChangesType const changes{
      letter_change.SetLevels(WordsAt(10u, 35u).GetWordsList(), {0u, 0u})};
  EXPECT_FALSE(changes.is_any_going) << "no letter must go";
  EXPECT_FALSE(changes.is_any_coming) << "no letter must come";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), face)) << "and the display must be left as it was";
}

/*!
 * Test that a change reset forgets the letters it took: every letter of the new time comes, and
 * none goes, whatever the display shows.
 */
TEST_F(LetterChangeTest, ForgetsTheLettersTakenOnReset) {
  LetterChange letter_change;

  StartFromADefaultDisplay();
  static_cast<void>(DrawClockFace(10u, 35u));
  letter_change.TakeFromDisplay();
  letter_change.Reset();

  LetterChange::ChangesType const changes{
      letter_change.SetLevels(WordsAt(10u, 35u).GetWordsList(), {0u, 0u})};
  EXPECT_FALSE(changes.is_any_going) << "with nothing taken, no letter must go";
  EXPECT_TRUE(changes.is_any_coming) << "and every letter of the time must come";
  EXPECT_FALSE(IsAnyPixelLit(ReadPixels())) << "so the level of those that come darkens them all";
}

}  // namespace
