// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That every animation ends on the time it was started for.

#include <gtest/gtest.h>

#include <array>
#include <string>

#include "AnimationError.h"
#include "AnimationExplodeWords.h"
#include "AnimationSnake.h"
#include "Animations.h"
#include "Clock.h"
#include "Display.h"
#include "DisplayManager.h"
#include "Pixels.h"
#include "RealTimeClock.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"
#include "utl/utility.h"

/*
 * The one promise every animation makes, and the one that is easy to break: whatever it
 * does in between, the display it leaves behind is the new time and nothing else.
 * Animation::FinishWithClockWords() exists because that was got wrong once - an animation
 * that places letters itself can leave a pixel of the previous time lit, and on a word
 * clock that is a word nobody notices is wrong.
 * The second promise is that they end at all. Both are checked for every animation there
 * is, so an added one is covered by being added to the enumeration.
 */
/*
 * The flicker makes its effect by switching the display off and on, and it used to end on
 * an off: the toggle happens before the decision to stop, so the last one always darkened.
 * Asked at the output rather than at the buffer, which is where it hid - the words are in
 * the buffer either way, and every existing check looked there.
 */
TEST(AnimationTest, FlickerLeavesTheDisplayOn) {
  Display& display{Display::GetInstance()};
  Animations& animations{Animations::GetInstance()};

  display.Enable();
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kFlicker);

  ShowClockFace(10u, 0u);
  SetTime(10u, 5u, 0u);
  DisplayManager::GetInstance().Task();
  /* Well past the flicker's own count, so the animation has certainly finished. */
  for (uint8_t tick{0u}; tick < 64u; tick++) {
    animations.Task(true);
  }

  EXPECT_TRUE(IsAnyOutputPixelLit()) << "a finished flicker must leave the display switched on";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

TEST(AnimationTest, EveryAnimationEndsOnTheNewTime) {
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

/*
 * Stepping the selection, which is the only way a control with no list reaches an
 * animation. Three things have to hold, and the third is why this does not reuse the walk
 * ModeType::kSequence already had: that one visits the favourites only, and a knob has to reach
 * an animation that is not one.
 */
TEST(AnimationTest, StepsThroughEveryOne) {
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

TEST(AnimationTest, SnakeLifetime) {
  // Automatic storage exercises the destructor that the long-lived animation pool
  // does not call during a normal firmware run.
  AnimationSnake snake;
  snake.Init();
  EXPECT_EQ(snake.GetState(), Animation::StateType::kIdle)
      << "a fresh snake animation must be idle";
}

namespace {

// Runs the current animation to its end, and says how many steps it took.
int RunAnimationToItsEnd() {
  Animations& animations{Animations::GetInstance()};
  int ticks{0};

  while ((animations.GetState() == Animations::StateType::kPending) && (ticks < 5000)) {
    animations.Task(true);
    ticks++;
  }
  return ticks;
}

}  // namespace

/*
 * A second run in mode kFixed, with no SetAnimation() between the two, against the same
 * transition run fresh. The facade used to initialise only when a selecting mode picked, so in
 * kFixed an animation kept the counters of its last run: Shift, Wipe, Squeeze and Explode words
 * took half their steps from the second word change on, which is every word change but the
 * first on a clock that has one animation selected. The test above selects before every run.
 */
TEST(AnimationTest, FixedModeRunsEveryTimeAsTheFirst) {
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

// Every animation reports a start from idle as one: Drop and Shift reported an error, which RPC
// 23 hands on as a failure for an animation that runs.
TEST(AnimationTest, EveryAnimationReportsItsStart) {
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

/*
 * What the setters refuse, and with which code: a refusal under another code would pass every
 * check of the settings, which each refusal leaves as they were.
 */
TEST(AnimationTest, SettersSayWhyTheyRefuse) {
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

/*
 * A display switched off - by hand, or by the night switch - stays off through the flicker.
 * Its Init() and every other step switched the display on, and Init() runs whenever it is
 * selected or picked; at night the night switch then gave the supply back as well.
 */
TEST(AnimationTest, FlickerLeavesADarkDisplayDark) {
  Display& display{Display::GetInstance()};
  Animations& animations{Animations::GetInstance()};

  DrawClockFace(10u, 4u);
  display.Disable();
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kFlicker);
  EXPECT_FALSE(display.IsEnabled()) << "selecting the flicker must leave a dark display dark";

  animations.SetTime(10u, 35u);
  bool ever_enabled{false};
  while (animations.GetState() == Animations::StateType::kPending) {
    animations.Task(true);
    ever_enabled = ever_enabled || display.IsEnabled();
  }
  EXPECT_TRUE(!ever_enabled && !display.IsEnabled())
      << "the flicker must not switch a dark display on";

  display.Enable();
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*
 * Modes 1 and 2 animate with animation 0 selected, which is how a clock comes: -A and -M are
 * independent. DisplayManager asked for the selection alone and drew the time without one.
 */
TEST(AnimationTest, SelectingModesAnimateWithNothingSelected) {
  Animations& animations{Animations::GetInstance()};

  animations.SetAnimation(Animations::AnimationIdType::kNone);
  animations.SetMode(Animations::ModeType::kRandom);
  SetTime(7u, 50u, 0u);
  DisplayManager::GetInstance().Task();
  EXPECT_EQ(animations.GetState(), Animations::StateType::kPending)
      << "a word change in mode 1 must start an animation with animation 0 selected";

  RunAnimationToItsEnd();
  animations.SetMode(Animations::ModeType::kFixed);
}

/*
 * Leaving a fade half way through puts the display's brightness back. The facade overwrote the
 * running fade with the new animation, and only the fade's own Init() clears the fade level.
 */
TEST(AnimationTest, LeavingAFadeUndimsTheDisplay) {
  Animations& animations{Animations::GetInstance()};
  Pixels const& pixels{Pixels::GetInstance()};

  // White at the default brightness: the case reads a lit pixel's red.
  StartFromADefaultDisplay();
  DrawClockFace(10u, 4u);
  uint8_t lit{0u};
  while ((lit < PIXELS_NUMBER_OF_PIXELS) && (pixels.GetPixel(lit).GetRed() == 0u)) {
    lit++;
  }
  Pixel::ColorType const before{pixels.GetPixel(lit).GetRed()};

  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kFade);
  animations.SetTime(10u, 35u);
  for (uint8_t tick{0u}; tick < 32u; tick++) {
    animations.Task(true);
  }
  Pixel::ColorType const faded{pixels.GetPixel(lit).GetRed()};

  animations.SetAnimation(Animations::AnimationIdType::kNone);
  EXPECT_TRUE((faded < before) && (pixels.GetPixel(lit).GetRed() == before))
      << "leaving a running fade must put the brightness back";
}

/*
 * Leaving a flicker half way switches the display back on: only the flicker's own Init() knows
 * that it switched the display off, so it runs before the next animation is made in its place.
 */
TEST(AnimationTest, LeavingAFlickerSwitchesTheDisplayBackOn) {
  Display& display{Display::GetInstance()};
  Animations& animations{Animations::GetInstance()};

  display.Enable();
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

/*
 * A word change during a fade or a flicker runs it on and ends it on the newer time, as every
 * other animation does. The two started over, a fade halfway down coming back up from full.
 */
TEST(AnimationTest, AWordChangeRunsAFadeOrFlickerOn) {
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

// Explode words on a dark display lights its first word on its first step. It used to start
// on a word of no length, and nothing was lit until that had travelled for nothing.
TEST(AnimationTest, ExplodeWordsLightsItsFirstWordOnADarkDisplay) {
  Animations& animations{Animations::GetInstance()};
  PixelBufferType const target{DrawClockFace(10u, 35u)};

  Display::GetInstance().Clear();
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kExplodeWords);
  animations.SetTime(10u, 35u);
  animations.Task(true);
  EXPECT_TRUE(IsAnyPixelLit(ReadPixels()))
      << "explode words must light its first word at once on a dark display";

  RunAnimationToItsEnd();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "and end on the time";
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*
 * Explode words takes a word for the pixels lit in a row from where it finds one, and used to
 * count them on by index past the end of the row, into the next. The last two pixels of the
 * centre row and the first of the row below made a word of three, which travelled with a pixel
 * of its own that had never been lit there. This case fails rather than hangs without the fix;
 * the next one hangs.
 */
TEST(AnimationTest, ExplodeWordsTakesAWordToTheEndOfItsRow) {
  Animations& animations{Animations::GetInstance()};
  Display& display{Display::GetInstance()};
  uint8_t constexpr kLastColumn{DISPLAY_NUMBER_OF_COLUMNS - 1u};
  uint8_t constexpr kRow{AnimationExplodeWords::kRowCenter};
  uint8_t constexpr kRowBelow{kRow + 1u};

  display.Clear();
  display.SetPixel(kLastColumn - 1u, kRow);
  display.SetPixel(kLastColumn, kRow);
  display.SetPixel(0u, kRowBelow);
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kExplodeWords);
  animations.SetTime(10u, 35u);
  animations.Task(true);

  // One step towards the centre: the word of two stands one column further left.
  uint8_t lit_in_row{0u};
  for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    if (display.GetPixel(column, kRow)) {
      lit_in_row++;
    }
  }
  EXPECT_TRUE((lit_in_row == 2u) && display.GetPixel(kLastColumn - 2u, kRow) &&
              display.GetPixel(kLastColumn - 1u, kRow) && display.GetPixel(0u, kRowBelow))
      << "explode words must end a word at the end of its row";

  RunAnimationToItsEnd();
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*
 * The same with every pixel lit, as the display test leaves it, and the way the fuzzer found it,
 * through the pixel command: the first word, from the start of the centre row, was 55 long. Its
 * centre column lay below 0 and wrapped round to 234 in a byte, so it travelled to the right, and
 * from column 201 on the loop that toggles it counted a byte towards 256, which it never reaches.
 * The clock hung in that one step, and without the fix this test hangs with it.
 */
TEST(AnimationTest, ExplodeWordsClearsADisplayWithEveryPixelLit) {
  Animations& animations{Animations::GetInstance()};
  Display& display{Display::GetInstance()};
  PixelBufferType const target{DrawClockFace(10u, 35u)};

  for (uint8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      display.SetPixel(column, row);
    }
  }
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kExplodeWords);
  animations.SetTime(10u, 35u);

  RunAnimationToItsEnd();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target))
      << "explode words must clear a display with every pixel lit and end on the time";
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

namespace {

// How much light the whole display is putting out, which is what a fade changes and a
// redraw does not.
uint32_t TotalIntensity(PixelBufferType const& pixels) {
  uint32_t total{0u};

  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    total += pixels[index].GetRed();
    total += pixels[index].GetGreen();
    total += pixels[index].GetBlue();
  }
  return total;
}

}  // namespace

/*
 * The fade's own promise, which the display it leaves behind cannot show: that it dims on
 * the way. It used to count a brightness nobody applied - the variable went down and up
 * and reached no pixel - so the animation was a pause with a hard change at the end of it.
 * The other half of this is what it must not touch: the brightness setting, which is what
 * Persistence writes to the store. A fade that dimmed by turning the setting down would
 * save its own half-way value as what the user asked for.
 */
TEST(AnimationTest, FadeDimsAndComesBack) {
  Animations& animations{Animations::GetInstance()};
  Display& display{Display::GetInstance()};

  // The case measures what reaches the output.
  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 35u)};
  uint8_t const brightness_before{display.GetBrightness()};

  DrawClockFace(10u, 4u);
  // As the next task would: the current limit follows the letters that are lit, and until now
  // those were what the case before left on the display.
  display.ApplyBrightness();
  uint32_t const intensity_before{TotalIntensity(ReadOutputPixels())};

  animations.SetAnimation(Animations::AnimationIdType::kFade);
  animations.SetTime(10u, 35u);

  // Far enough in to be measurable, far short of the swap: the level counts down one per
  // task from 255.
  for (int tick{0}; tick < 64; tick++) {
    animations.Task(true);
  }
  /*
   * At the output, because that is where the dimming is in both configurations: in the
   * colour's dimmed copy, or in the strip's master where the strip does the dimming and the
   * buffer keeps every colour at full strength.
   */
  EXPECT_LT(TotalIntensity(ReadOutputPixels()), intensity_before)
      << "the fade must dim what is on the display";

  int ticks{0};
  while ((animations.GetState() == Animations::StateType::kPending) && (ticks < 5000)) {
    animations.Task(true);
    ticks++;
  }

  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "the fade must come back to full brightness";
  EXPECT_EQ(display.GetBrightness(), brightness_before)
      << "the fade must leave the brightness setting alone";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}
