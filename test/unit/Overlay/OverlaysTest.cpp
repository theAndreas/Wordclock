// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The date and temperature overlays - when they may start, what they show, and how long they hold
// the display.

#include "Overlays.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <string_view>

#include "Animations.h"
#include "OverlayError.h"
#include "RealTimeClock.h"
#include "Showpiece.h"
#include "Temperature.h"
#include "Text.h"
#include "sim/DS3231.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Overlay/OverlaysFixture.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the temperature overlay shows nothing at all until a reading exists, which a clock
 * built without the chip never has, and then the reading in its shown form, with the degree sign.
 *
 * - No reading: kNothingToShow.
 * - A reading of 21.5 degrees: it starts, and shows "21.5" with the degree sign and "C".
 */
TEST_F(OverlaysTest, ShowsTheTemperatureOnceThereIsAReading) {
  Overlays& overlays{Overlays::GetInstance()};

  DS3231::ClearSimulatedTemperature();
  Temperature::GetInstance().Task();
  overlays.SetTemperatureIsActive(true);
  EXPECT_EQ(overlays.ShowTemperatureNow(), OverlayError::kNothingToShow)
      << "an overlay with no reading must not start";

  DS3231::SetSimulatedTemperature(215);
  Temperature::GetInstance().Task();
  EXPECT_TRUE(overlays.ShowTemperatureNow().IsOk()) << "a reading must let the overlay start";
  // Split around the escape on purpose: "\xB0C" would swallow the C as a third hex digit
  // and stop compiling, which is the trap this string invites.
  EXPECT_EQ(std::string_view{overlays.GetTemperatureString()},
            "21.5\xB0"
            "C")
      << "the overlay must show the dialled-in reading";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "the overlay must end again";

  // Left as it was found, for a run of every case in one process: an active temperature
  // overlay would take the display away from the case after it.
  overlays.SetTemperatureIsActive(false);
  DS3231::ClearSimulatedTemperature();
  Temperature::GetInstance().Task();
}

/*!
 * Test that the date overlay writes the date without leading zeros, read back rather than off the
 * display: a scrolling text shows a few letters at a time. Its two ends are the shortest date and
 * the longest, which fills the buffer up to its terminator.
 *
 * - 1 March 2026: "1.3.2026".
 * - 31 December 2099: "31.12.2099", whole.
 */
TEST_F(OverlaysTest, WritesTheDateWithoutLeadingZeros) {
  Overlays& overlays{Overlays::GetInstance()};
  RealTimeClock& clock{RealTimeClock::GetInstance()};
  ClockDate const before{clock.GetDate()};
  overlays.SetDateIsActive(true);

  // A day and a month of one digit each, with no leading zero.
  clock.SetDate(ClockDate{2026u, 3u, 1u});
  EXPECT_TRUE(overlays.ShowDateNow().IsOk()) << "the date overlay must start";
  EXPECT_EQ(std::string_view{overlays.GetDateString()}, "1.3.2026")
      << "the date must be written without leading zeros";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "the overlay must end again";

  // The longest date there is, which fills the buffer to its terminator.
  clock.SetDate(ClockDate{2099u, 12u, 31u});
  EXPECT_TRUE(overlays.ShowDateNow().IsOk()) << "the date overlay must start";
  EXPECT_EQ(std::string_view{overlays.GetDateString()}, "31.12.2099")
      << "the longest date must be written whole";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "the overlay must end again";

  overlays.SetDateIsActive(false);
  clock.SetDate(before);
}

/*!
 * Test that an overlay starts on its second of a minute its raster covers and ends by itself after
 * exactly its endurance, which is the part of it no display can reveal: the raster is a minute
 * count and one particular second, and the endurance is counted in the same task. Driven a second
 * at a time, the way the clock does.
 *
 * - A period or an endurance of 0, or a font past the last: refused, and the setting kept.
 * - Every fourth minute for three seconds, minute 8: not at second 29, shown at 30.
 * - A second at a time on: it ends by itself after three seconds, not one longer.
 * - Minute 9, which the raster does not cover: not shown.
 * - Switched off, minute 12: not shown.
 */
TEST_F(OverlaysTest, StartsOnItsSecondAndEndsAfterItsEndurance) {
  Overlays& overlays{Overlays::GetInstance()};

  /* Every fourth minute, for three seconds. */
  EXPECT_TRUE(overlays.SetDatePeriodInMinutes(4u).IsOk()) << "the period must be accepted";
  EXPECT_TRUE(overlays.SetDateEnduranceInSeconds(3u).IsOk()) << "the endurance must be accepted";
  EXPECT_TRUE((overlays.SetDatePeriodInMinutes(0u) == OverlayError::kInvalidPeriod) &&
              (overlays.GetDatePeriodInMinutes() == 4u))
      << "a period of 0 must be refused, and the period kept";
  EXPECT_TRUE((overlays.SetDateEnduranceInSeconds(0u) == OverlayError::kInvalidEndurance) &&
              (overlays.GetDateEnduranceInSeconds() == 3u))
      << "and so must an endurance of 0";
  Text::FontType const font{overlays.GetDateFont()};
  EXPECT_TRUE((overlays.SetDateFont(static_cast<Text::FontType>(Text::kNumberOfFonts)) ==
               OverlayError::kInvalidFont) &&
              (overlays.GetDateFont() == font))
      << "and a font past the last";
  overlays.SetDateMonth(0u);
  overlays.SetDateDay(0u);
  overlays.SetDateValidInDays(0u);
  overlays.SetDateIsActive(true);

  /* A minute the raster covers, but before the second it starts on. */
  SetTime(10u, 8u, 29u);
  overlays.Task();
  EXPECT_NE(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "an overlay must not start before its second";

  SetTime(10u, 8u, 30u);
  overlays.Task();
  EXPECT_EQ(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "an overlay must start on its second";

  /*
   * It ends by itself, after exactly the endurance it was given: three seconds, ending on
   * the third. It used to ask whether the time was up before counting, and ran one longer.
   */
  int seconds{0};
  for (uint8_t second{31u};
       (second < 59u) && (overlays.GetState() == Overlays::OverlayType::StateType::kShow);
       second++) {
    SetTime(10u, 8u, second);
    overlays.Task();
    seconds++;
  }
  EXPECT_NE(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "an overlay must end by itself";
  EXPECT_EQ(seconds, 3) << "and after exactly the endurance it was given";

  /* A minute the raster does not cover. */
  SetTime(10u, 9u, 30u);
  overlays.Task();
  EXPECT_NE(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "an overlay must not start outside its period";

  /* Switched off, it does not fire at all. */
  overlays.SetDateIsActive(false);
  SetTime(10u, 12u, 30u);
  overlays.Task();
  EXPECT_NE(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "an overlay that is switched off must stay away";
}

/*!
 * Test that an overlay switched off, or reset, while it shows ends its show as Abort() would: its
 * text stops, and the next overlay starts by its period. It used to go straight to switched off,
 * leaving the text scrolling over the clock and the show timer standing, and no overlay started by
 * its period again until a "show now" had run.
 *
 * - Switched off while it shows: its text stops; switched on, the next minute starts it.
 * - Reset while it shows: its text stops; set up again, the next minute starts it.
 */
TEST_F(OverlaysTest, EndsItsShowWhenSwitchedOffOrReset) {
  Overlays& overlays{Overlays::GetInstance()};

  ConfigureDateOverlayEveryMinute();
  SetTime(10u, 20u, 29u);
  overlays.Task();
  SetTime(10u, 20u, 30u);
  overlays.Task();
  SetTime(10u, 20u, 32u);
  overlays.Task();
  EXPECT_EQ(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "the date overlay must show";

  overlays.SetDateIsActive(false);
  EXPECT_EQ(Text::GetInstance().GetState(), Text::StateType::kIdle)
      << "an overlay switched off while it shows must stop its text";
  overlays.SetDateIsActive(true);
  EXPECT_TRUE(DateOverlayStartsIn(21u)) << "and the next start by period must come";

  SetTime(10u, 22u, 29u);
  overlays.Task();
  SetTime(10u, 22u, 30u);
  overlays.Task();
  overlays.ResetToDefaults();
  EXPECT_EQ(Text::GetInstance().GetState(), Text::StateType::kIdle)
      << "an overlay reset while it shows must stop its text";
  ConfigureDateOverlayEveryMinute();
  EXPECT_TRUE(DateOverlayStartsIn(23u))
      << "and the next start by period must come after a reset too";

  overlays.SetDateIsActive(false);
}

/*!
 * Test that an overlay that starts ends a running animation, by its period and by "show now" alike.
 * Both draw on the same display, and an animation still running at second 30 - Fade at its default
 * speed, any at a low one - drew its pixels into the scrolling text.
 */
TEST_F(OverlaysTest, EndsARunningAnimationWhenItStarts) {
  Overlays& overlays{Overlays::GetInstance()};
  Animations& animations{Animations::GetInstance()};

  ConfigureDateOverlayEveryMinute();
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(FirstAnimation());

  DrawClockFace(10u, 4u);
  animations.SetTime(10u, 35u);
  SetTime(10u, 30u, 29u);
  overlays.Task();
  EXPECT_EQ(animations.GetState(), Animations::StateType::kPending)
      << "the animation must be running";
  SetTime(10u, 30u, 30u);
  overlays.Task();
  EXPECT_EQ(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "the date overlay must start";
  EXPECT_EQ(animations.GetState(), Animations::StateType::kIdle)
      << "an overlay that starts by its period must end a running animation";
  overlays.Abort();

  DrawClockFace(10u, 4u);
  animations.SetTime(10u, 35u);
  EXPECT_TRUE(overlays.ShowDateNow().IsOk()) << "the date overlay must start now";
  EXPECT_EQ(animations.GetState(), Animations::StateType::kIdle)
      << "an overlay shown now must end a running animation";
  overlays.Abort();

  animations.SetAnimation(Animations::AnimationIdType::kNone);
  overlays.SetDateIsActive(false);
}

/*!
 * Test that valid-in-days counts from the date on: 24 December and three days is 24 to 27 December,
 * and across the end of the year as well. It used to count in both directions, and the days before
 * the date only within its month - 21 December, but not 31 December for 2 January.
 *
 * - 24 December and three days: not on the 21st, on the 24th and the 27th, not on the 28th.
 * - 30 December and five days: on 3 January.
 * - 2 January and five days: not on 31 December before it.
 */
TEST_F(OverlaysTest, CountsTheValidDaysFromTheDate) {
  Overlays& overlays{Overlays::GetInstance()};

  ConfigureDateOverlayEveryMinute();
  overlays.SetDateMonth(12u);
  overlays.SetDateDay(24u);
  overlays.SetDateValidInDays(3u);

  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 21u));
  EXPECT_FALSE(DateOverlayStartsIn(40u)) << "valid-in-days must not reach the days before the date";
  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 24u));
  EXPECT_TRUE(DateOverlayStartsIn(41u)) << "the date itself must be in the window";
  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 27u));
  EXPECT_TRUE(DateOverlayStartsIn(42u)) << "the last day of the window must be in it";
  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 28u));
  EXPECT_FALSE(DateOverlayStartsIn(43u)) << "the day after the window must not be in it";

  overlays.SetDateMonth(12u);
  overlays.SetDateDay(30u);
  overlays.SetDateValidInDays(5u);
  RealTimeClock::GetInstance().SetDate(ClockDate(2027u, 1u, 3u));
  EXPECT_TRUE(DateOverlayStartsIn(44u)) << "the window must reach across the end of the year";

  overlays.SetDateMonth(1u);
  overlays.SetDateDay(2u);
  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 31u));
  EXPECT_FALSE(DateOverlayStartsIn(45u)) << "nor the days before the date across the year";

  overlays.SetDateMonth(0u);
  overlays.SetDateDay(0u);
  overlays.SetDateValidInDays(0u);
  overlays.SetDateIsActive(false);
}

/*!
 * Test that a new clock shows the fireworks at the turn of the year, for a minute, and only then.
 *
 * - The last second of the year: not yet.
 * - Midnight: shown, the fireworks running; a minute later: over, the fireworks stopped.
 * - The next midnight, 2 January: not shown.
 */
TEST_F(OverlaysTest, ShowsTheFireworksAtTheTurnOfTheYear) {
  StartFromANewClock();
  ClockDate const new_year{2027u, 1u, 1u};

  EXPECT_FALSE(IsShowingAt(ClockDate{2026u, 12u, 31u}, ClockTime{23u, 59u, 59u}))
      << "the fireworks must wait for midnight";
  EXPECT_TRUE(IsShowingAt(new_year, ClockTime{0u, 0u, 0u})) << "and start with the new year";
  EXPECT_TRUE(Showpiece::GetInstance().IsRunning()) << "with the rockets going up";

  Overlays& overlays{Overlays::GetInstance()};
  int seconds{0};
  while ((overlays.GetState() == Overlays::OverlayType::StateType::kShow) && (seconds < 100)) {
    seconds++;
    SetTime(0u, static_cast<uint8_t>(seconds / 60), static_cast<uint8_t>(seconds % 60));
    overlays.Task();
  }
  EXPECT_EQ(seconds, 60) << "they must end after a minute";
  EXPECT_FALSE(Showpiece::GetInstance().IsRunning()) << "with no rocket going up any more";

  EXPECT_FALSE(IsShowingAt(ClockDate{2027u, 1u, 2u}, ClockTime{0u, 0u, 0u}))
      << "the night after must have none";
}

/*!
 * Test that the showpiece starts at the first second of its minute that the clock shows, and once:
 * a clock that reads its time from the chip passes over a second now and then, and passing over
 * the first one of the year would have cost the fireworks until the next.
 *
 * - From 23:59:59 to 0:00:01: started.
 * - Ended after its five seconds: not started again within the minute.
 */
TEST_F(OverlaysTest, StartsTheShowpieceOnceInItsMinute) {
  StartFromANewClock();
  Overlays& overlays{Overlays::GetInstance()};
  ClockDate const new_year{2027u, 1u, 1u};
  EXPECT_TRUE(overlays.SetShowpieceEnduranceInSeconds(5u).IsOk()) << "the endurance must be taken";

  EXPECT_FALSE(IsShowingAt(ClockDate{2026u, 12u, 31u}, ClockTime{23u, 59u, 59u}))
      << "the minute before must have none";
  EXPECT_TRUE(IsShowingAt(new_year, ClockTime{0u, 0u, 1u}))
      << "a second passed over must not cost the start";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "it must be showing to be ended";
  EXPECT_FALSE(IsShowingAt(new_year, ClockTime{0u, 0u, 30u}))
      << "it must not start a second time in its minute";
}

/*!
 * Test that a "show now" before the minute of the showpiece does not stand for its start: whoever
 * tries the button shortly before midnight must still get the fireworks of the new year.
 *
 * - Shown by hand at 23:59:59 for a second: over at midnight.
 * - A second later: started anew.
 */
TEST_F(OverlaysTest, StartsTheShowpieceAfterAShowByHand) {
  StartFromANewClock();
  Overlays& overlays{Overlays::GetInstance()};
  ClockDate const old_year{2026u, 12u, 31u};
  ClockDate const new_year{2027u, 1u, 1u};
  EXPECT_TRUE(overlays.SetShowpieceEnduranceInSeconds(1u).IsOk()) << "the endurance must be taken";

  EXPECT_FALSE(IsShowingAt(old_year, ClockTime{23u, 59u, 59u})) << "nothing must show yet";
  EXPECT_TRUE(overlays.ShowShowpieceNow().IsOk()) << "the show by hand must start";
  EXPECT_FALSE(IsShowingAt(new_year, ClockTime{0u, 0u, 0u})) << "and be over after its second";
  EXPECT_TRUE(IsShowingAt(new_year, ClockTime{0u, 0u, 1u}))
      << "the fireworks of the new year must still come";

  overlays.ResetToDefaults();
}

/*!
 * Test that a clock switched on in the minute of the showpiece does not start it. One that was
 * never set stands at midnight on 1 January, and would show the fireworks each time it gets power.
 */
TEST_F(OverlaysTest, KeepsTheShowpieceFromAClockThatIsNotSet) {
  StartFromANewClock();

  EXPECT_FALSE(IsShowingAt(ClockDate{}, ClockTime{0u, 0u, 1u}))
      << "a clock that is not set must not start the fireworks";
}

/*!
 * Test that the showpiece starts at the hour and the minute it is given, on every day without a
 * month and a day, that a time that is none of a day is refused, and that a "show now" starts it
 * at any time, but not once it is switched off.
 */
TEST_F(OverlaysTest, StartsTheShowpieceWhenItIsTold) {
  StartFromANewClock();
  Overlays& overlays{Overlays::GetInstance()};
  ClockDate const any_day{2026u, 6u, 15u};

  overlays.SetShowpieceMonth(0u);
  overlays.SetShowpieceDay(0u);
  EXPECT_TRUE(overlays.SetShowpieceHour(18u).IsOk()) << "an hour of the day must be taken";
  EXPECT_TRUE(overlays.SetShowpieceMinute(45u).IsOk()) << "and so must a minute";
  EXPECT_EQ(overlays.SetShowpieceHour(24u), OverlayError::kInvalidTime) << "24 is no hour";
  EXPECT_EQ(overlays.SetShowpieceMinute(60u), OverlayError::kInvalidTime) << "60 is no minute";

  EXPECT_FALSE(IsShowingAt(any_day, ClockTime{17u, 45u, 0u})) << "the hour must match";
  EXPECT_FALSE(IsShowingAt(any_day, ClockTime{18u, 44u, 1u})) << "and so must the minute";
  EXPECT_TRUE(IsShowingAt(any_day, ClockTime{18u, 45u, 0u})) << "at both it must start";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "it must be showing to be ended";

  EXPECT_TRUE(overlays.ShowShowpieceNow().IsOk()) << "asked for now, it must start at any time";
  EXPECT_EQ(overlays.ShowShowpieceNow(), OverlayError::kBusy) << "but not over a show";
  overlays.SetShowpieceIsActive(false);
  EXPECT_FALSE(Showpiece::GetInstance().IsRunning()) << "switched off, it must end";
  EXPECT_EQ(overlays.ShowShowpieceNow(), OverlayError::kSwitchedOff) << "and stay away";

  overlays.ResetToDefaults();
}

/*!
 * Test that the overlay shows the piece it is set to, from its next start on, that one that is none
 * is refused, and that a new clock has the fireworks.
 */
TEST_F(OverlaysTest, ShowsThePieceItIsSetTo) {
  StartFromANewClock();
  Overlays& overlays{Overlays::GetInstance()};
  EXPECT_EQ(overlays.GetShowpiecePiece(), Showpiece::PieceType::kFireworks) << "a new clock's";

  EXPECT_TRUE(overlays.SetShowpiecePiece(Showpiece::PieceType::kRainbow).IsOk()) << "it is a piece";
  EXPECT_EQ(overlays.SetShowpiecePiece(Showpiece::PieceType::kNumberOfPieces),
            OverlayError::kInvalidPiece)
      << "the number of pieces is none";
  EXPECT_EQ(overlays.GetShowpiecePiece(), Showpiece::PieceType::kRainbow) << "and changes nothing";

  EXPECT_TRUE(overlays.ShowShowpieceNow().IsOk()) << "it must start";
  Showpiece::GetInstance().Task();
  EXPECT_EQ(CountLit(ReadPicture()), DISPLAY_NUMBER_OF_PIXELS) << "and show the rainbow";

  overlays.ResetToDefaults();
  EXPECT_EQ(overlays.GetShowpiecePiece(), Showpiece::PieceType::kFireworks) << "as a reset does";
}

}  // namespace
