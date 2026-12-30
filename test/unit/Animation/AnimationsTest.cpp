// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the animations' facade promises of every animation: that it ends, on the time it was
// started for, and how it is selected, stepped and left.

#include "Animations.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>
#include <string>

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "DisplayManager.h"
#include "Pixel.h"
#include "Pixels.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"
#include "utl/utility.h"

namespace {

/*!
 * Test that every animation comes to an end, and leaves the new time on the display and nothing
 * else. Those are the promises every animation makes, and the second is the one that is easy to
 * break: whatever it does in between, the display it leaves behind is the new time.
 * Animation::FinishWithClockWords() exists because that was got wrong once - an animation that
 * places letters itself can leave a pixel of the previous time lit, and on a word clock that is a
 * word nobody notices is wrong. Both are checked for every animation there is, so an added one is
 * covered by being added to the enumeration.
 */
TEST(AnimationsTest, EndsEveryAnimationOnTheNewTime) {
  // A generous bound rather than a tight one: what it is here for is a runaway, not a
  // measurement. The longest of them walks all 110 pixels several times over.
  constexpr int kTickLimit{5000};

  Clock::GetInstance().SetMode(Clock::ModeType::kWessi);
  Animations& animations{Animations::GetInstance()};
  animations.SetMode(Animations::ModeType::kFixed);

  /* Two times whose word sets differ in every part: hour, minute and the "it is". */
  PixelBufferType const target{DrawClockFace(10u, 35u)};

  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    auto const animation_id{static_cast<Animations::AnimationIdType>(id)};
    std::string description;

    // The display holds the previous time when a word change starts, which is what
    // the animations transition away from.
    DrawClockFace(10u, 4u);
    animations.SetAnimation(animation_id);
    animations.SetTime(10u, 35u);

    int ticks{0};
    while ((animations.GetState() == Animations::StateType::kPending) && (ticks < kTickLimit)) {
      animations.Task(true);
      ticks++;
    }

    description = "animation " + std::to_string(id) + " must come to an end";
    EXPECT_LT(ticks, kTickLimit) << description.c_str();

    description = "animation " + std::to_string(id) + " must leave the new time behind";
    EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << description.c_str();
  }

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that stepping the selection, which is the only way a control with no list reaches an
 * animation, reaches every animation, steps back the same way, and reaches one that is no
 * favourite. The third is why this does not reuse the walk ModeType::kSequence already had: that
 * one visits the favourites only, and a knob has to reach an animation that is not one.
 *
 * - Forward once per animation from "none": every one, "none" among them, and back on "none".
 * - Back from "none": the last animation; forward again: "none".
 * - Forward from "none" with the first animation no favourite: that animation.
 */
TEST(AnimationsTest, StepsThroughEveryAnimation) {
  Animations& animations{Animations::GetInstance()};
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kNone);

  // The round closes, and "no animation" is part of it - a knob is the only way back to
  // it for somebody without a phone.
  std::array<bool, Animations::kNumberOfAnimations> seen{};
  for (uint8_t step{0u}; step < Animations::kNumberOfAnimations; step++) {
    seen[utl::to_underlying(animations.GetAnimation())] = true;
    animations.NextAnimation();
  }

  bool all_seen{true};
  for (bool const was_seen : seen) {
    if (!was_seen) {
      all_seen = false;
    }
  }
  EXPECT_TRUE(all_seen) << "stepping must reach every animation, and \"none\" among them";
  EXPECT_EQ(animations.GetAnimation(), Animations::AnimationIdType::kNone)
      << "and must wrap back to the one it started on";

  /* One back is one forward undone, at the end where the wrapping happens. */
  animations.PreviousAnimation();
  EXPECT_EQ(utl::to_underlying(animations.GetAnimation()), (Animations::kNumberOfAnimations - 1u))
      << "one back from \"none\" must be the last animation";
  animations.NextAnimation();
  EXPECT_EQ(animations.GetAnimation(), Animations::AnimationIdType::kNone)
      << "and one forward again must undo it";

  /* An animation that no mode would pick has to be reachable by hand. */
  Animations::AnimationIdType const not_a_favourite{FirstAnimation()};
  EXPECT_TRUE(animations.SetFavourite(not_a_favourite, false).IsOk())
      << "dropping one favourite of many must be allowed";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
  animations.NextAnimation();
  EXPECT_EQ(animations.GetAnimation(), not_a_favourite)
      << "stepping must reach an animation that is not a favourite";

  EXPECT_TRUE(animations.SetFavourite(not_a_favourite, true).IsOk())
      << "and it must go back to being one";
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that a second run in mode kFixed, with no SetAnimation() between the two, takes the steps of
 * the same transition run fresh and ends on the time. The facade used to initialise only when a
 * selecting mode picked, so in kFixed an animation kept the counters of its last run: Shift, Wipe,
 * Squeeze and Explode words took half their steps from the second word change on, which is every
 * word change but the first on a clock that has one animation selected.
 * EndsEveryAnimationOnTheNewTime selects before every run.
 */
TEST(AnimationsTest, RunsEveryTimeAsTheFirstInFixedMode) {
  Animations& animations{Animations::GetInstance()};
  animations.SetMode(Animations::ModeType::kFixed);
  PixelBufferType const target{DrawClockFace(10u, 4u)};

  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    auto const animation_id{static_cast<Animations::AnimationIdType>(id)};

    DrawClockFace(10u, 4u);
    animations.SetAnimation(animation_id);
    animations.SetTime(10u, 35u);
    RunAnimationToItsEnd();
    animations.SetTime(10u, 4u);
    int const second{RunAnimationToItsEnd()};
    bool const second_ends_on_the_time{ArePixelsEqual(ReadPixels(), target)};

    DrawClockFace(10u, 35u);
    animations.SetAnimation(animation_id);
    animations.SetTime(10u, 4u);
    int const fresh{RunAnimationToItsEnd()};

    EXPECT_TRUE((second == fresh) && second_ends_on_the_time)
        << "a second run in mode kFixed must take the steps of a fresh one and end on the time";
  }
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that every animation reports a start from idle as one, and has nothing left to show once it
 * has ended. Drop and Shift reported an error, which RPC 23 hands on as a failure for an animation
 * that runs.
 */
TEST(AnimationsTest, ReportsTheStartOfEveryAnimation) {
  Animations& animations{Animations::GetInstance()};
  animations.SetMode(Animations::ModeType::kFixed);

  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    DrawClockFace(10u, 4u);
    animations.SetAnimation(static_cast<Animations::AnimationIdType>(id));
    EXPECT_TRUE(animations.SetTime(10u, 35u).IsOk()) << "an animation that starts must say so";
    RunAnimationToItsEnd();
    EXPECT_EQ(animations.Show(), AnimationError::kNoneRunning)
        << "and once it has ended, it has nothing left to show";
  }
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that the setters refuse what they cannot take, each with its code, and leave the settings as
 * they were: a refusal under another code would pass every check of the settings.
 *
 * - An id past the last, to select or to give a speed: kInvalidAnimation.
 * - A mode past the last: kInvalidMode.
 * - "None" as a favourite: kInvalidAnimation.
 * - The last favourite taken out: kLastFavourite.
 */
TEST(AnimationsTest, RefusesEachBadSettingWithItsCode) {
  Animations& animations{Animations::GetInstance()};
  Animations::AnimationIdType const first{FirstAnimation()};
  auto const past_the_last{
      static_cast<Animations::AnimationIdType>(Animations::kNumberOfAnimations)};

  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(first);
  EXPECT_TRUE((animations.SetAnimation(past_the_last) == AnimationError::kInvalidAnimation) &&
              (animations.GetAnimation() == first))
      << "an id past the last is no animation to select";
  EXPECT_EQ(animations.SetTaskCycle(past_the_last, 1u), AnimationError::kInvalidAnimation)
      << "nor one to give a speed";
  EXPECT_TRUE((animations.SetMode(static_cast<Animations::ModeType>(Animations::kNumberOfModes)) ==
               AnimationError::kInvalidMode) &&
              (animations.GetMode() == Animations::ModeType::kFixed))
      << "and a mode past the last is no mode";

  EXPECT_TRUE((animations.SetFavourite(Animations::AnimationIdType::kNone, true) ==
               AnimationError::kInvalidAnimation) &&
              !animations.IsFavourite(Animations::AnimationIdType::kNone))
      << "\"none\" is no animation to make a favourite";

  // Down to the one favourite, which the modes that pick among them could not do without.
  // Id 0 is "none" and never one, so the walks start behind it.
  std::array<bool, Animations::kNumberOfAnimations> favourites_before{};
  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    favourites_before[id] = animations.IsFavourite(static_cast<Animations::AnimationIdType>(id));
  }
  animations.SetFavourite(first, true);
  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    auto const animation{static_cast<Animations::AnimationIdType>(id)};
    if (animation != first) {
      animations.SetFavourite(animation, false);
    }
  }
  EXPECT_TRUE((animations.SetFavourite(first, false) == AnimationError::kLastFavourite) &&
              animations.IsFavourite(first))
      << "and the last favourite cannot be taken out";

  // Every favourite on first, so that taking the extra ones out never meets the last.
  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    animations.SetFavourite(static_cast<Animations::AnimationIdType>(id), true);
  }
  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    if (!favourites_before[id]) {
      animations.SetFavourite(static_cast<Animations::AnimationIdType>(id), false);
    }
  }
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that putting the animations back to how a new clock has them makes every animation a
 * favourite again, the last one among them, and leaves "none" out: the favourites are one bit per
 * id, and the bits at the two ends are the ones a mask of the wrong width gets wrong.
 */
TEST(AnimationsTest, MakesEveryAnimationAFavouriteAgainOnReset) {
  Animations& animations{Animations::GetInstance()};
  auto const last{static_cast<Animations::AnimationIdType>(Animations::kNumberOfAnimations - 1u)};

  animations.SetFavourite(FirstAnimation(), false);
  animations.SetFavourite(last, false);
  animations.ResetToDefaults();

  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    EXPECT_TRUE(animations.IsFavourite(static_cast<Animations::AnimationIdType>(id)))
        << "animation " << static_cast<int>(id) << " must be a favourite again";
  }
  EXPECT_FALSE(animations.IsFavourite(Animations::AnimationIdType::kNone))
      << "\"none\" is no animation, and never a favourite";
}

/*!
 * Test that mode 2 runs the favourites in turn, one per word change: from nothing run yet the first
 * favourite, then the next favourite past every animation that is not one, and from the last
 * animation round to the first again. The two favourites are the first and the last id, so the walk
 * passes both ends.
 */
TEST(AnimationsTest, RunsTheFavouritesInTurnInSequenceMode) {
  Animations& animations{Animations::GetInstance()};
  Animations::AnimationIdType const first{FirstAnimation()};
  auto const last{static_cast<Animations::AnimationIdType>(Animations::kNumberOfAnimations - 1u)};

  animations.ResetToDefaults();
  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    auto const animation{static_cast<Animations::AnimationIdType>(id)};
    if ((animation != first) && (animation != last)) {
      animations.SetFavourite(animation, false);
    }
  }
  animations.SetMode(Animations::ModeType::kSequence);

  animations.SetTime(10u, 35u);
  EXPECT_EQ(animations.GetCurrentAnimation(), first)
      << "with nothing run yet, the first favourite must run";
  RunAnimationToItsEnd();
  animations.SetTime(10u, 40u);
  EXPECT_EQ(animations.GetCurrentAnimation(), last)
      << "the next favourite must run, past every animation that is not one";
  RunAnimationToItsEnd();
  animations.SetTime(10u, 45u);
  EXPECT_EQ(animations.GetCurrentAnimation(), first)
      << "after the last animation, the walk must go round to the first";
  RunAnimationToItsEnd();

  animations.ResetToDefaults();
}

/*!
 * Test that modes 1 and 2 animate a word change with animation 0 selected, which is how a clock
 * comes: -A and -M are independent. DisplayManager asked for the selection alone and drew the time
 * without one.
 */
TEST(AnimationsTest, AnimatesInASelectingModeWithNothingSelected) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  // The latch on a quarter to eight first, so that ten to eight is a word change whatever a case
  // before, or this one in an earlier repeat, left in it. Its pixels are not read.
  static_cast<void>(ShowClockFace(7u, 45u));
  animations.SetMode(Animations::ModeType::kRandom);
  SetTime(7u, 50u, 0u);
  DisplayManager::GetInstance().Task();
  EXPECT_EQ(animations.GetState(), Animations::StateType::kPending)
      << "a word change in mode 1 must start an animation with animation 0 selected";

  RunAnimationToItsEnd();
  animations.SetMode(Animations::ModeType::kFixed);
}

/*!
 * Test that leaving a fade half way through puts the display's brightness back. The facade
 * overwrote the running fade with the new animation, and only the fade's own Init() clears the fade
 * level.
 */
TEST(AnimationsTest, UndimsTheDisplayWhenAFadeIsLeft) {
  Animations& animations{Animations::GetInstance()};
  Pixels const& pixels{Pixels::GetInstance()};

  // White at the default brightness: the case reads a lit pixel's red, at the output, where the
  // brightness has arrived whether the colour or the strip dims.
  StartFromADefaultDisplay();
  DrawClockFace(10u, 4u);
  uint8_t lit{0u};
  while ((lit < PIXELS_NUMBER_OF_PIXELS) && (pixels.GetOutputPixel(lit).GetRed() == 0u)) {
    lit++;
  }
  Pixel::ColorType const before{pixels.GetOutputPixel(lit).GetRed()};

  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kFade);
  animations.SetTime(10u, 35u);
  for (uint8_t tick{0u}; tick < 32u; tick++) {
    animations.Task(true);
  }
  Pixel::ColorType const faded{pixels.GetOutputPixel(lit).GetRed()};

  animations.SetAnimation(Animations::AnimationIdType::kNone);
  EXPECT_TRUE((faded < before) && (pixels.GetOutputPixel(lit).GetRed() == before))
      << "leaving a running fade must put the brightness back";
}

/*!
 * Test that leaving a flicker half way switches the display back on: only the flicker's own Init()
 * knows that it switched the display off, so it runs before the next animation is made in its
 * place.
 */
TEST(AnimationsTest, SwitchesTheDisplayOnAgainWhenAFlickerIsLeft) {
  Display const& display{Display::GetInstance()};
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kFlicker);
  ShowClockFace(10u, 0u);
  SetTime(10u, 5u, 0u);
  DisplayManager::GetInstance().Task();
  uint8_t tick{0u};
  while (display.IsEnabled() && (tick < 64u)) {
    animations.Task(true);
    tick++;
  }
  bool const switched_off{!display.IsEnabled()};

  animations.SetAnimation(Animations::AnimationIdType::kNone);
  EXPECT_TRUE(switched_off && display.IsEnabled())
      << "leaving a flicker half way must switch the display back on";
}

/*!
 * Test that a word change during a fade or a flicker, refused as busy, runs it on in the steps of a
 * fresh run and ends it on the newer time, as every other animation does. The two started over, a
 * fade halfway down coming back up from full.
 */
TEST(AnimationsTest, RunsAFadeOrFlickerOnThroughAWordChange) {
  Animations& animations{Animations::GetInstance()};
  animations.SetMode(Animations::ModeType::kFixed);
  std::array const ids{Animations::AnimationIdType::kFade, Animations::AnimationIdType::kFlicker};

  for (Animations::AnimationIdType const id : ids) {
    PixelBufferType const target{DrawClockFace(10u, 40u)};

    DrawClockFace(10u, 4u);
    animations.SetAnimation(id);
    animations.SetTime(10u, 35u);
    int const fresh{RunAnimationToItsEnd()};

    DrawClockFace(10u, 4u);
    animations.SetAnimation(id);
    animations.SetTime(10u, 35u);
    for (uint8_t tick{0u}; tick < 3u; tick++) {
      animations.Task(true);
    }
    bool const refused{animations.SetTime(10u, 40u) == AnimationError::kBusy};
    int const interrupted{3 + RunAnimationToItsEnd()};

    EXPECT_TRUE(refused && (interrupted == fresh) && ArePixelsEqual(ReadPixels(), target))
        << "a word change must run a fade or flicker on and end it on the newer time";
  }
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

}  // namespace
