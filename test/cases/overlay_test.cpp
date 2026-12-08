// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The three overlays - when they may start, what they show, and how long they hold the display.

#include <gtest/gtest.h>
#include <stdint.h>

#include <string_view>

#include "Animations.h"
#include "Clock.h"
#include "Display.h"
#include "DisplayManager.h"
#include "DisplayManagerError.h"
#include "OverlayError.h"
#include "Overlays.h"
#include "Pixels.h"
#include "RealTimeClock.h"
#include "Temperature.h"
#include "TemperatureError.h"
#include "Text.h"
#include "sim/DS3231.h"
#include "test/check.h"
#include "utl/array.h"
#include "utl/index_error.h"
#include "utl/span.h"

/*
 * The procedures that act now rather than at the next word change. What makes them worth
 * testing is the state they are asked for in: the display has been written to by something
 * that is not the clock, and nothing in the firmware takes it back - the latch sees the
 * same word set and leaves the letters alone, for up to five minutes.
 */
TEST(OverlayTest, ShowNowProcedures) {
  Clock::GetInstance().SetMode(Clock::ModeType::kWessi);
  Animations& animations{Animations::GetInstance()};
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kNone);

  DisplayManager& display_manager{DisplayManager::GetInstance()};
  Overlays& overlays{Overlays::GetInstance()};
  Display& display{Display::GetInstance()};

  SetTime(10u, 4u, 0u);
  display_manager.Task();
  PixelBufferType const clock_face{ReadPixels()};

  display.Test();
  EXPECT_TRUE(!ArePixelsEqual(ReadPixels(), clock_face))
      << "the display test must reach the letters";
  display_manager.Task();
  EXPECT_TRUE(!ArePixelsEqual(ReadPixels(), clock_face))
      << "a task inside the same word set must not undo the display test";
  EXPECT_TRUE(display_manager.RefreshClock().IsOk()) << "the clock must be refreshable";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), clock_face))
      << "the refresh must put the clock face back";

  animations.SetAnimation(FirstAnimation());
  EXPECT_TRUE(DisplayManager::StartAnimation().IsOk())
      << "the selected animation must start on demand";
  EXPECT_TRUE(animations.GetState() == Animations::StateType::kPending)
      << "the started animation must be running";
  EXPECT_TRUE(display_manager.AbortAnimation().IsOk()) << "a running animation must be abortable";
  EXPECT_TRUE(animations.GetState() == Animations::StateType::kIdle)
      << "the aborted animation must be idle";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), clock_face)) << "the abort must put the clock face back";
  animations.SetAnimation(Animations::AnimationIdType::kNone);

  // An overlay owns the display while it shows, so both clock procedures step aside
  // instead of drawing underneath it.
  overlays.SetDateIsActive(true);
  EXPECT_TRUE(overlays.ShowDateNow().IsOk()) << "an active overlay must start on demand";
  EXPECT_TRUE(overlays.GetState() == Overlays::OverlayType::StateType::kShow)
      << "the started overlay must show";
  EXPECT_TRUE(overlays.ShowDateNow() == OverlayError::kBusy)
      << "a second overlay must not start while one shows";
  EXPECT_TRUE(display_manager.RefreshClock() == DisplayManagerError::kOverlayShowing)
      << "the clock must not be refreshed under an overlay";
  EXPECT_TRUE(DisplayManager::StartAnimation() == DisplayManagerError::kOverlayShowing)
      << "no animation must start under an overlay";

  // Stands in for what the overlay's text draws, which needs the scheduler this test
  // does not run: what matters here is that the clock comes back over it.
  display_manager.Task();
  display.Test();

  EXPECT_TRUE(overlays.Abort().IsOk()) << "a showing overlay must be abortable";
  EXPECT_TRUE(overlays.GetState() != Overlays::OverlayType::StateType::kShow)
      << "the aborted overlay must stop showing";
  EXPECT_TRUE(overlays.Abort() == OverlayError::kNoneShowing)
      << "aborting with no overlay showing must be refused";

  display_manager.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), clock_face))
      << "the end of an overlay must put the clock face back";

  overlays.SetDateIsActive(false);
  EXPECT_TRUE(overlays.ShowDateNow() == OverlayError::kSwitchedOff)
      << "a switched-off overlay must not be started";
}

/*
 * The temperature overlay shows nothing at all until a reading exists, which a clock built
 * without the chip never has. Then the string, in both forms: from the simulated reading down
 * to the lowest one the type holds, and a buffer one char short of each. How a real register
 * pair becomes a reading is checked in the ESP32 host tests, where there is a driver to read
 * it with.
 */
TEST(OverlayTest, TemperatureOverlayWithoutSensor) {
  Overlays& overlays{Overlays::GetInstance()};

  DS3231::ClearSimulatedTemperature();
  Temperature::GetInstance().Task();

  Temperature const& temperature{Temperature::GetInstance()};
  utl::array<char, Temperature::kStringLength> none{{'x'}};
  EXPECT_TRUE((temperature.GetTemperature().status() == TemperatureError::kNoReading) &&
              (temperature.GetTemperatureString(none) == TemperatureError::kNoReading) &&
              (none[0] == '\0'))
      << "without a reading there is no temperature, and no string of one";

  overlays.SetTemperatureIsActive(true);
  EXPECT_TRUE(overlays.ShowTemperatureNow() == OverlayError::kNothingToShow)
      << "an overlay with no reading must not start";

  DS3231::SetSimulatedTemperature(215);
  Temperature::GetInstance().Task();
  EXPECT_TRUE(overlays.ShowTemperatureNow().IsOk()) << "a reading must let the overlay start";
  // Split around the escape on purpose: "\xB0C" would swallow the C as a third hex digit
  // and stop compiling, which is the trap this string invites.
  EXPECT_TRUE(
      "21.5\xB0"
      "C" == std::string_view{overlays.GetTemperatureString()})
      << "the overlay must show the dialled-in reading";

  /*
   * The reported form must stay free of the degree sign: it travels the web socket, and
   * a text frame carrying a raw Latin-1 byte is closed by the browser as invalid UTF-8
   * rather than drawn. This is the one assertion standing between that and a regression.
   */
  utl::array<char, Temperature::kStringLength> reported{};
  EXPECT_TRUE(Temperature::GetInstance().GetTemperatureString(reported).IsOk() &&
              ("21.5C" == std::string_view{reported.data()}))
      << "the reported reading must carry no degree sign";

  // Below zero and below one degree: the sign and each part of the number are written apart,
  // and each part has to end where its digits do.
  DS3231::SetSimulatedTemperature(-5);
  Temperature::GetInstance().Task();
  EXPECT_TRUE(Temperature::GetInstance().GetTemperatureString(reported).IsOk() &&
              ("-0.5C" == std::string_view{reported.data()}))
      << "a reading below zero must keep its sign and its leading zero";

  // The lowest reading the type holds, which the buffers are sized for, and whose magnitude
  // has no twin in its own type.
  DS3231::SetSimulatedTemperature(INT16_MIN);
  Temperature::GetInstance().Task();
  EXPECT_TRUE(Temperature::GetInstance().GetTemperatureString(reported).IsOk() &&
              ("-3276.8C" == std::string_view{reported.data()}))
      << "the lowest reading must be written whole";
  utl::array<char, Temperature::kStringToShowLength> shown{};
  // \260 is the degree sign, 0xB0: an octal escape ends after three digits, a hex one would take
  // the C as a digit too.
  EXPECT_TRUE(Temperature::GetInstance().GetTemperatureStringToShow(shown).IsOk() &&
              ("-3276.8\260C" == std::string_view{shown.data()}))
      << "and so must its shown form";

  // One char short of what each form needs: refused, and left an empty string.
  utl::array<char, Temperature::kStringLength - 1u> short_by_one{{'x'}};
  EXPECT_TRUE((Temperature::GetInstance().GetTemperatureString(short_by_one) ==
               utl::IndexError::kOutOfRange) &&
              (short_by_one[0] == '\0'))
      << "a buffer too short for the reading must be refused and emptied";
  EXPECT_TRUE(Temperature::GetInstance().GetTemperatureString(utl::span<char>{}) ==
              utl::IndexError::kOutOfRange)
      << "a buffer with no room at all must be refused without a write";
  utl::array<char, Temperature::kStringToShowLength - 1u> shown_short_by_one{{'x'}};
  EXPECT_TRUE((Temperature::GetInstance().GetTemperatureStringToShow(shown_short_by_one) ==
               utl::IndexError::kOutOfRange) &&
              (shown_short_by_one[0] == '\0'))
      << "the shown form needs its degree sign's byte as well";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "the overlay must end again";

  // Left as it was found, for a run of every case in one process: an active temperature
  // overlay would take the display away from the case after it.
  overlays.SetTemperatureIsActive(false);
  DS3231::ClearSimulatedTemperature();
  Temperature::GetInstance().Task();
}

/*
 * The date as the overlay writes it, read back rather than off the display: a scrolling text
 * shows a few letters at a time. Its two ends are the shortest date and the longest, which
 * fills the buffer up to its terminator.
 */
TEST(OverlayTest, DateOverlayWritesTheDate) {
  Overlays& overlays{Overlays::GetInstance()};
  RealTimeClock& clock{RealTimeClock::GetInstance()};
  ClockDate const before{clock.GetDate()};
  overlays.SetDateIsActive(true);

  // A day and a month of one digit each, with no leading zero.
  clock.SetDate(ClockDate{2026u, 3u, 1u});
  EXPECT_TRUE(overlays.ShowDateNow().IsOk()) << "the date overlay must start";
  EXPECT_TRUE("1.3.2026" == std::string_view{overlays.GetDateString()})
      << "the date must be written without leading zeros";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "the overlay must end again";

  // The longest date there is, which fills the buffer to its terminator.
  clock.SetDate(ClockDate{2099u, 12u, 31u});
  EXPECT_TRUE(overlays.ShowDateNow().IsOk()) << "the date overlay must start";
  EXPECT_TRUE("31.12.2099" == std::string_view{overlays.GetDateString()})
      << "the longest date must be written whole";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "the overlay must end again";

  overlays.SetDateIsActive(false);
  clock.SetDate(before);
}

/*
 * When an overlay shows and for how long, which is the part of it no display can reveal:
 * the raster is a minute count and one particular second, and the endurance is counted in
 * the same task. Driven a second at a time, the way the clock does.
 */
TEST(OverlayTest, PeriodAndEndurance) {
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
  EXPECT_TRUE(overlays.GetState() != Overlays::OverlayType::StateType::kShow)
      << "an overlay must not start before its second";

  SetTime(10u, 8u, 30u);
  overlays.Task();
  EXPECT_TRUE(overlays.GetState() == Overlays::OverlayType::StateType::kShow)
      << "an overlay must start on its second";

  /*
   * It ends by itself, after exactly the endurance it was given: three seconds, ending on
   * the third. It used to ask whether the time was up before counting, and ran one longer.
   */
  int seconds{0};
  for (byte second{31u};
       (second < 59u) && (overlays.GetState() == Overlays::OverlayType::StateType::kShow);
       second++) {
    SetTime(10u, 8u, second);
    overlays.Task();
    seconds++;
  }
  EXPECT_TRUE(overlays.GetState() != Overlays::OverlayType::StateType::kShow)
      << "an overlay must end by itself";
  EXPECT_TRUE(seconds == 3) << "and after exactly the endurance it was given";

  /* A minute the raster does not cover. */
  SetTime(10u, 9u, 30u);
  overlays.Task();
  EXPECT_TRUE(overlays.GetState() != Overlays::OverlayType::StateType::kShow)
      << "an overlay must not start outside its period";

  /* Switched off, it does not fire at all. */
  overlays.SetDateIsActive(false);
  SetTime(10u, 12u, 30u);
  overlays.Task();
  EXPECT_TRUE(overlays.GetState() != Overlays::OverlayType::StateType::kShow)
      << "an overlay that is switched off must stay away";
}

namespace {

// Starts the date overlay by its period in `minute` of 10 o'clock, if it will, and says whether
// it did; a show it started is ended again. Overlays acts once per second, so the second before
// is passed through first.
bool DateOverlayStartsIn(byte minute) {
  Overlays& overlays{Overlays::GetInstance()};

  SetTime(10u, minute, 29u);
  overlays.Task();
  SetTime(10u, minute, 30u);
  overlays.Task();
  bool const started{overlays.GetState() == Overlays::OverlayType::StateType::kShow};
  overlays.Abort();
  return started;
}

void ConfigureDateOverlayEveryMinute() {
  Overlays& overlays{Overlays::GetInstance()};

  overlays.SetDatePeriodInMinutes(1u);
  overlays.SetDateEnduranceInSeconds(10u);
  overlays.SetDateMonth(0u);
  overlays.SetDateDay(0u);
  overlays.SetDateValidInDays(0u);
  overlays.SetDateIsActive(true);
}

}  // namespace

/*
 * An overlay switched off, or reset, while it shows ends its show as Abort() would: its text
 * stops, and the next overlay starts by its period. It used to go straight to switched off,
 * leaving the text scrolling over the clock and the show timer standing, and no overlay
 * started by its period again until a "show now" had run.
 */
TEST(OverlayTest, SwitchedOffWhileItShows) {
  Overlays& overlays{Overlays::GetInstance()};

  ConfigureDateOverlayEveryMinute();
  SetTime(10u, 20u, 29u);
  overlays.Task();
  SetTime(10u, 20u, 30u);
  overlays.Task();
  SetTime(10u, 20u, 32u);
  overlays.Task();
  EXPECT_TRUE(overlays.GetState() == Overlays::OverlayType::StateType::kShow)
      << "the date overlay must show";

  overlays.SetDateIsActive(false);
  EXPECT_TRUE(Text::GetInstance().GetState() == Text::StateType::kIdle)
      << "an overlay switched off while it shows must stop its text";
  overlays.SetDateIsActive(true);
  EXPECT_TRUE(DateOverlayStartsIn(21u)) << "and the next start by period must come";

  SetTime(10u, 22u, 29u);
  overlays.Task();
  SetTime(10u, 22u, 30u);
  overlays.Task();
  overlays.ResetToDefaults();
  EXPECT_TRUE(Text::GetInstance().GetState() == Text::StateType::kIdle)
      << "an overlay reset while it shows must stop its text";
  ConfigureDateOverlayEveryMinute();
  EXPECT_TRUE(DateOverlayStartsIn(23u))
      << "and the next start by period must come after a reset too";

  overlays.SetDateIsActive(false);
}

/*
 * An overlay that starts ends a running animation, by its period and by "show now" alike. Both
 * draw on the same display, and an animation still running at second 30 - Fade at its default
 * speed, any at a low one - drew its pixels into the scrolling text.
 */
TEST(OverlayTest, StartingOverlayEndsTheAnimation) {
  Overlays& overlays{Overlays::GetInstance()};
  Animations& animations{Animations::GetInstance()};

  ConfigureDateOverlayEveryMinute();
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(FirstAnimation());

  DrawClockFace(10u, 4u);
  animations.SetTime(10u, 35u);
  SetTime(10u, 30u, 29u);
  overlays.Task();
  EXPECT_TRUE(animations.GetState() == Animations::StateType::kPending)
      << "the animation must be running";
  SetTime(10u, 30u, 30u);
  overlays.Task();
  EXPECT_TRUE(overlays.GetState() == Overlays::OverlayType::StateType::kShow)
      << "the date overlay must start";
  EXPECT_TRUE(animations.GetState() == Animations::StateType::kIdle)
      << "an overlay that starts by its period must end a running animation";
  overlays.Abort();

  DrawClockFace(10u, 4u);
  animations.SetTime(10u, 35u);
  EXPECT_TRUE(overlays.ShowDateNow().IsOk()) << "the date overlay must start now";
  EXPECT_TRUE(animations.GetState() == Animations::StateType::kIdle)
      << "an overlay shown now must end a running animation";
  overlays.Abort();

  animations.SetAnimation(Animations::AnimationIdType::kNone);
  overlays.SetDateIsActive(false);
}

/*
 * Valid-in-days counts from the date on: 24 December and three days is 24 to 27 December, and
 * across the end of the year as well. It used to count in both directions, and the days before
 * the date only within its month - 21 December, but not 31 December for 2 January.
 */
TEST(OverlayTest, ValidInDaysCountsFromTheDate) {
  Overlays& overlays{Overlays::GetInstance()};

  ConfigureDateOverlayEveryMinute();
  overlays.SetDateMonth(12u);
  overlays.SetDateDay(24u);
  overlays.SetDateValidInDays(3u);

  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 21u));
  EXPECT_TRUE(!DateOverlayStartsIn(40u)) << "valid-in-days must not reach the days before the date";
  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 24u));
  EXPECT_TRUE(DateOverlayStartsIn(41u)) << "the date itself must be in the window";
  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 27u));
  EXPECT_TRUE(DateOverlayStartsIn(42u)) << "the last day of the window must be in it";
  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 28u));
  EXPECT_TRUE(!DateOverlayStartsIn(43u)) << "the day after the window must not be in it";

  overlays.SetDateMonth(12u);
  overlays.SetDateDay(30u);
  overlays.SetDateValidInDays(5u);
  RealTimeClock::GetInstance().SetDate(ClockDate(2027u, 1u, 3u));
  EXPECT_TRUE(DateOverlayStartsIn(44u)) << "the window must reach across the end of the year";

  overlays.SetDateMonth(1u);
  overlays.SetDateDay(2u);
  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 12u, 31u));
  EXPECT_TRUE(!DateOverlayStartsIn(45u)) << "nor the days before the date across the year";

  overlays.SetDateMonth(0u);
  overlays.SetDateDay(0u);
  overlays.SetDateValidInDays(0u);
  overlays.SetDateIsActive(false);
}
