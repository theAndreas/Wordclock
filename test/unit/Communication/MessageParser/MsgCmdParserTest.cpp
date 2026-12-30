// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The commands as a line arrives over the serial port or the web socket: the number picks the
// parser, the options change the clock.

#include "MsgCmdParser.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>
#include <string>

#include "Animations.h"
#include "BH1750.h"
#include "Clock.h"
#include "ColorCycle.h"
#include "Communication.h"
#include "Display.h"
#include "Illuminance.h"
#include "NightSwitch.h"
#include "Overlays.h"
#include "Persistence/persistence.h"
#include "Pixels.h"
#include "Power.h"
#include "RealTimeClock.h"
#include "Showpiece.h"
#include "StorageError.h"
#include "System.h"
#include "SystemError.h"
#include "Text.h"
#include "WebFrontend.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Communication/MessageParser/MsgCmdParserFixture.h"
#include "test/support/printers.h"
#include "utl/string_view.h"
#include "utl/utility.h"

namespace {

/*!
 * Test that each option of the time command sets its part of the time, and that one the clock
 * refuses and digits that are no number are dropped without taking the rest of the line along.
 */
TEST_F(MsgCmdParserTest, SetsTheClockOnATimeCommand) {
  ClockTime const before{RealTimeClock::GetInstance().GetTime()};

  SetTime(8u, 15u, 0u);
  Send(CommandType::kTime, "-H12 -M34 -S56");
  EXPECT_TRUE(IsTime(12u, 34u, 56u)) << "each option of the time command sets its part of the time";

  Send(CommandType::kTime, "-M7");
  EXPECT_TRUE(IsTime(12u, 7u, 56u)) << "an option the command does not carry keeps its part";

  // Out of the clock's range but not of the option's uint8, so it is the time that refuses
  // it - and the rest of the line still applies.
  Send(CommandType::kTime, "-H24 -M8");
  EXPECT_TRUE(IsTime(12u, 8u, 56u)) << "an hour of 24 is refused and the minute after it still set";
  Send(CommandType::kTime, "-M60 -S60");
  EXPECT_TRUE(IsTime(12u, 8u, 56u)) << "a minute or a second of 60 is refused";

  // A number is its digits alone, and a minus without one is the option behind it.
  Send(CommandType::kTime, "-H 9 -M+9");
  EXPECT_TRUE(IsTime(12u, 8u, 56u)) << "a space or a plus before the digits is no number";
  Send(CommandType::kTime, "-H-M9");
  EXPECT_TRUE(IsTime(12u, 9u, 56u))
      << "an option without a number leaves the one behind it to be read";
  Send(CommandType::kTime, "-H-1-M8");
  EXPECT_TRUE(IsTime(12u, 8u, 56u)) << "and so does one with a minus, which an hour cannot take";

  Send(CommandType::kTime, "");
  EXPECT_TRUE(IsTime(12u, 8u, 56u)) << "the command without options is a query";

  RealTimeClock::GetInstance().SetTime(before);
}

/*!
 * Test that each option of the date command sets its part of the date, and that the calendar
 * refuses each part past its bounds.
 */
TEST_F(MsgCmdParserTest, SetsTheCalendarOnADateCommand) {
  ClockDate const before{RealTimeClock::GetInstance().GetDate()};

  RealTimeClock::GetInstance().SetDate(ClockDate(2026u, 3u, 1u));
  Send(CommandType::kDate, "-Y2030 -M6 -D15");
  EXPECT_TRUE(IsDate(2030u, 6u, 15u))
      << "each option of the date command sets its part of the date";

  Send(CommandType::kDate, "-D20");
  EXPECT_TRUE(IsDate(2030u, 6u, 20u)) << "an option the command does not carry keeps its part";

  Send(CommandType::kDate, "-Y1999");
  Send(CommandType::kDate, "-Y2100");
  EXPECT_TRUE(IsDate(2030u, 6u, 20u)) << "a year outside 2000 to 2099 is refused";
  Send(CommandType::kDate, "-M0");
  Send(CommandType::kDate, "-M13");
  EXPECT_TRUE(IsDate(2030u, 6u, 20u)) << "a month outside 1 to 12 is refused";
  Send(CommandType::kDate, "-D0");
  Send(CommandType::kDate, "-D32");
  EXPECT_TRUE(IsDate(2030u, 6u, 20u)) << "a day outside 1 to 31 is refused";

  RealTimeClock::GetInstance().SetDate(before);
}

/*!
 * Test that the clock mode command selects the regional mode but refuses one past the last, and
 * switches whether ES IST stands at every time.
 */
TEST_F(MsgCmdParserTest, SetsTheWordingOnAClockModeCommand) {
  Clock& clock{Clock::GetInstance()};
  Clock::ModeType const mode_before{clock.GetMode()};
  bool const it_is_before{clock.GetShowItIsPermanently()};

  clock.SetMode(Clock::ModeType::kWessi);
  Send(CommandType::kClockMode, Option('M', utl::to_underlying(Clock::ModeType::kOssi)));
  EXPECT_EQ(clock.GetMode(), Clock::ModeType::kOssi) << "-M selects the regional mode";

  Send(CommandType::kClockMode, Option('M', Clock::kNumberOfModes));
  EXPECT_EQ(clock.GetMode(), Clock::ModeType::kOssi) << "a mode past the last is refused";

  Send(CommandType::kClockMode, "-I1");
  EXPECT_TRUE(clock.GetShowItIsPermanently()) << "-I1 has ES IST stand at every time";
  Send(CommandType::kClockMode, "-I0");
  EXPECT_FALSE(clock.GetShowItIsPermanently()) << "and -I0 only at the full and the half hour";

  clock.SetMode(mode_before);
  clock.SetShowItIsPermanently(it_is_before);
}

/*!
 * Test that the colour command sets the three channels together or one alone, and that the words
 * already lit take the colour at once.
 */
TEST_F(MsgCmdParserTest, RecoloursTheWordsOnADisplayColorCommand) {
  Display& display{Display::GetInstance()};
  Pixel const before{display.GetColor()};

  display.SetColor(255u, 255u, 255u);
  DrawClockFace(10u, 0u);
  Send(CommandType::kDisplayColor, "-R10 -G20 -B30");
  EXPECT_TRUE(IsColor(display.GetColor(), 10u, 20u, 30u))
      << "the colour command sets all three channels";
  // Against the same face drawn in the new colour rather than against the three values: the
  // buffer holds the colour already dimmed.
  PixelBufferType const recoloured{ReadPixels()};
  EXPECT_TRUE(ArePixelsEqual(recoloured, DrawClockFace(10u, 0u)))
      << "and the words already lit take the colour at once";

  Send(CommandType::kDisplayColor, "-G200");
  EXPECT_TRUE(IsColor(display.GetColor(), 10u, 200u, 30u))
      << "a channel the command does not carry keeps its value";

  display.SetColor(before);
  display.Clear();
}

/*!
 * Test that the colour cycle's command sets its speed, starts it and stops it: it paints the
 * words in its own hue while it runs, and gives them back the colour of command 2, which it
 * leaves alone, when it stops. Its hue is read, not set.
 */
TEST_F(MsgCmdParserTest, StartsAndStopsTheColourCycleOnItsCommand) {
  ColorCycle& cycle{ColorCycle::GetInstance()};
  Display& display{Display::GetInstance()};
  Pixel const color_before{display.GetColor()};
  uint8_t const task_cycle_before{cycle.GetTaskCycle()};

  cycle.SetIsActive(false);
  display.SetColor(10u, 20u, 30u);
  PixelBufferType const chosen{DrawClockFace(10u, 0u)};

  Send(CommandType::kColorCycle, "-S7");
  EXPECT_EQ(cycle.GetTaskCycle(), 7u) << "-S sets the ticks per step of hue";
  EXPECT_FALSE(cycle.GetIsActive()) << "without starting the cycle";

  Send(CommandType::kColorCycle, "-A1");
  EXPECT_TRUE(cycle.GetIsActive()) << "-A1 starts the cycle";
  EXPECT_FALSE(ArePixelsEqual(ReadPixels(), chosen))
      << "which paints the words in its own hue at once";
  EXPECT_TRUE(IsColor(display.GetColor(), 10u, 20u, 30u))
      << "while the colour of command 2 is kept";

  uint8_t const hue{cycle.GetHue()};
  Send(CommandType::kColorCycle, Option('H', (hue + 1u) % 256u));
  EXPECT_EQ(cycle.GetHue(), hue) << "the hue is answered but cannot be set";

  Send(CommandType::kColorCycle, "-A0");
  EXPECT_FALSE(cycle.GetIsActive()) << "-A0 stops the cycle";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), chosen))
      << "and puts the colour of command 2 back at once";

  cycle.SetTaskCycle(task_cycle_before);
  display.SetColor(color_before);
  display.Clear();
}

/*!
 * Test that the night switch command sets the window's start, end and brightness, none of which
 * switches the night on, and that the switch itself turns it on and off.
 */
TEST_F(MsgCmdParserTest, SetsTheNightWindowOnANightSwitchCommand) {
  NightSwitch& night_switch{NightSwitch::GetInstance()};
  ClockTime const time_before{RealTimeClock::GetInstance().GetTime()};
  bool const active_before{night_switch.GetIsActive()};
  NightSwitch::HourType const start_hour_before{night_switch.GetStartHour()};
  NightSwitch::MinuteType const start_minute_before{night_switch.GetStartMinute()};
  NightSwitch::HourType const end_hour_before{night_switch.GetEndHour()};
  NightSwitch::MinuteType const end_minute_before{night_switch.GetEndMinute()};
  uint8_t const brightness_before{night_switch.GetNightBrightness()};

  // Noon, well outside the window, so switching it on below has no night to start.
  SetTime(12u, 0u, 0u);
  night_switch.SetIsActive(false);

  Send(CommandType::kNightSwitch, "-H22 -M30 -E6 -N15 -B40");
  EXPECT_TRUE((night_switch.GetStartHour() == 22u) && (night_switch.GetStartMinute() == 30u))
      << "-H and -M set the start of the night";
  EXPECT_TRUE((night_switch.GetEndHour() == 6u) && (night_switch.GetEndMinute() == 15u))
      << "-E and -N set its end";
  EXPECT_EQ(night_switch.GetNightBrightness(), 40u) << "-B sets what the night dims to";
  EXPECT_FALSE(night_switch.GetIsActive()) << "none of them switches the night switch on";

  Send(CommandType::kNightSwitch, "-A1");
  EXPECT_TRUE(night_switch.GetIsActive()) << "-A1 switches it on";
  Send(CommandType::kNightSwitch, "-A0");
  EXPECT_FALSE(night_switch.GetIsActive()) << "and -A0 off";

  night_switch.SetStartHour(start_hour_before);
  night_switch.SetStartMinute(start_minute_before);
  night_switch.SetEndHour(end_hour_before);
  night_switch.SetEndMinute(end_minute_before);
  night_switch.SetNightBrightness(brightness_before);
  night_switch.SetIsActive(active_before);
  RealTimeClock::GetInstance().SetTime(time_before);
}

/*!
 * Test that every option of the temperature overlay's command sets its value, that the values it
 * refuses leave the one before, and that its switch turns it on and off. Without the overlay its
 * command does not exist, and the case has nothing to send.
 */
TEST_F(MsgCmdParserTest, SetsTheTemperatureOverlayOnItsCommand) {
#if OVERLAYS_SUPPORT_TEMPERATURE
  Overlays& overlays{Overlays::GetInstance()};
  auto const period_before{overlays.GetTemperaturePeriodInMinutes()};
  auto const endurance_before{overlays.GetTemperatureEnduranceInSeconds()};
  auto const month_before{overlays.GetTemperatureMonth()};
  auto const day_before{overlays.GetTemperatureDay()};
  auto const valid_in_days_before{overlays.GetTemperatureValidInDays()};
  uint8_t const speed_before{overlays.GetTemperatureSpeed()};
  Text::FontType const font_before{overlays.GetTemperatureFont()};
  bool const active_before{overlays.GetTemperatureIsActive()};
  unsigned const font{(static_cast<unsigned>(utl::to_underlying(font_before)) + 1u) %
                      Text::kNumberOfFonts};

  Send(CommandType::kOverlayTemperature, "-P15 -E8 -M3 -D4 -V5 -S100 " + Option('F', font));
  EXPECT_EQ(overlays.GetTemperaturePeriodInMinutes(), 15u) << "-P sets the period";
  EXPECT_EQ(overlays.GetTemperatureEnduranceInSeconds(), 8u) << "-E sets the endurance";
  EXPECT_TRUE((overlays.GetTemperatureMonth() == 3u) && (overlays.GetTemperatureDay() == 4u))
      << "-M and -D set the date it is limited to";
  EXPECT_EQ(overlays.GetTemperatureValidInDays(), 5u) << "-V sets the days it goes on for";
  EXPECT_EQ(overlays.GetTemperatureSpeed(), 100u) << "-S sets the speed of the text";
  EXPECT_EQ(static_cast<unsigned>(utl::to_underlying(overlays.GetTemperatureFont())), font)
      << "-F sets the font";

  Send(CommandType::kOverlayTemperature, "-P0 -E0 " + Option('F', Text::kNumberOfFonts));
  EXPECT_EQ(overlays.GetTemperaturePeriodInMinutes(), 15u) << "a period of 0 is refused";
  EXPECT_EQ(overlays.GetTemperatureEnduranceInSeconds(), 8u) << "an endurance of 0 is refused";
  EXPECT_EQ(static_cast<unsigned>(utl::to_underlying(overlays.GetTemperatureFont())), font)
      << "a font past the last is refused";

  Send(CommandType::kOverlayTemperature, "-A1");
  EXPECT_TRUE(overlays.GetTemperatureIsActive()) << "-A1 switches the overlay on";
  Send(CommandType::kOverlayTemperature, "-A0");
  EXPECT_FALSE(overlays.GetTemperatureIsActive()) << "and -A0 off";

  overlays.SetTemperaturePeriodInMinutes(period_before);
  overlays.SetTemperatureEnduranceInSeconds(endurance_before);
  overlays.SetTemperatureMonth(month_before);
  overlays.SetTemperatureDay(day_before);
  overlays.SetTemperatureValidInDays(valid_in_days_before);
  overlays.SetTemperatureSpeed(speed_before);
  overlays.SetTemperatureFont(font_before);
  overlays.SetTemperatureIsActive(active_before);
#endif
}

/*!
 * Test that the procedures of the display take effect: the colour's steps and reset, the
 * brightness's steps, and the switches of the automatic, the gamma correction and the display,
 * each on, toggled and off.
 */
TEST_F(MsgCmdParserTest, ChangesTheDisplayOnAProcedureCall) {
  Display& display{Display::GetInstance()};
  Pixel const color_before{display.GetColor()};
  uint8_t const brightness_before{display.GetBrightness()};
  bool const automatic_before{display.GetBrightnessUseAutomatic()};
  bool const gamma_before{display.GetBrightnessUseGammaCorrection()};
  bool const enabled_before{display.IsEnabled()};

  display.SetColor(100u, 100u, 100u);
  Call(RpcIdType::kDisplayColorRedIncrement);
  Call(RpcIdType::kDisplayColorGreenIncrement);
  Call(RpcIdType::kDisplayColorGreenIncrement);
  Call(RpcIdType::kDisplayColorBlueDecrement);
  EXPECT_TRUE(IsColor(display.GetColor(), 101u, 102u, 99u))
      << "the colour procedures step one channel each";
  Call(RpcIdType::kDisplayColorRedDecrement);
  Call(RpcIdType::kDisplayColorGreenDecrement);
  Call(RpcIdType::kDisplayColorBlueIncrement);
  EXPECT_TRUE(IsColor(display.GetColor(), 100u, 101u, 100u)) << "in both directions";
  Call(RpcIdType::kDisplayColorReset);
  EXPECT_TRUE(IsColor(display.GetColor(), 255u, 255u, 255u))
      << "and the reset makes it white again";

  display.SetBrightness(100u);
  Call(RpcIdType::kDisplayBrightnessIncrement);
  EXPECT_EQ(display.GetBrightness(), 101u) << "the brightness steps up by one";
  Call(RpcIdType::kDisplayBrightnessDecrement);
  Call(RpcIdType::kDisplayBrightnessDecrement);
  EXPECT_EQ(display.GetBrightness(), 99u) << "and down by one";

  Call(RpcIdType::kDisplayBrightnessAutomaticOn);
  EXPECT_TRUE(display.GetBrightnessUseAutomatic()) << "the automatic is switched on";
  Call(RpcIdType::kDisplayBrightnessAutomaticToggle);
  EXPECT_FALSE(display.GetBrightnessUseAutomatic()) << "toggled off";
  Call(RpcIdType::kDisplayBrightnessAutomaticToggle);
  EXPECT_TRUE(display.GetBrightnessUseAutomatic()) << "toggled on again";
  Call(RpcIdType::kDisplayBrightnessAutomaticOff);
  EXPECT_FALSE(display.GetBrightnessUseAutomatic()) << "and switched off";

  Call(RpcIdType::kDisplayBrightnessGammaCorrectionOn);
  EXPECT_TRUE(display.GetBrightnessUseGammaCorrection()) << "the gamma correction is switched on";
  Call(RpcIdType::kDisplayBrightnessGammaCorrectionToggle);
  EXPECT_FALSE(display.GetBrightnessUseGammaCorrection()) << "toggled off";
  Call(RpcIdType::kDisplayBrightnessGammaCorrectionToggle);
  EXPECT_TRUE(display.GetBrightnessUseGammaCorrection()) << "toggled on again";
  Call(RpcIdType::kDisplayBrightnessGammaCorrectionOff);
  EXPECT_FALSE(display.GetBrightnessUseGammaCorrection()) << "and switched off";

  Call(RpcIdType::kDisplayDisable);
  EXPECT_FALSE(display.IsEnabled()) << "the display is switched off";
  Call(RpcIdType::kDisplayToggle);
  EXPECT_TRUE(display.IsEnabled()) << "toggled on";
  Call(RpcIdType::kDisplayToggle);
  EXPECT_FALSE(display.IsEnabled()) << "toggled off again";
  Call(RpcIdType::kDisplayEnable);
  EXPECT_TRUE(display.IsEnabled()) << "and switched on";

  display.SetColor(color_before);
  display.SetBrightness(brightness_before);
  display.SetBrightnessUseAutomatic(automatic_before);
  display.SetBrightnessUseGammaCorrection(gamma_before);
  if (enabled_before) {
    display.Enable();
  } else {
    display.Disable();
  }
}

/*!
 * Test that the procedures that step through a selection wrap round at its end: the animations
 * both ways, the regional modes forward.
 */
TEST_F(MsgCmdParserTest, WrapsASelectionRoundOnAProcedureCall) {
  Animations& animations{Animations::GetInstance()};
  Clock& clock{Clock::GetInstance()};
  Animations::AnimationIdType const animation_before{animations.GetAnimation()};
  Clock::ModeType const mode_before{clock.GetMode()};
  auto const last_animation{
      static_cast<Animations::AnimationIdType>(Animations::kNumberOfAnimations - 1u)};

  EXPECT_TRUE(animations.SetAnimation(last_animation).IsOk())
      << "the last animation must be selectable";
  Call(RpcIdType::kAnimationNext);
  EXPECT_EQ(animations.GetAnimation(), Animations::AnimationIdType::kNone)
      << "after the last animation comes id 0";
  Call(RpcIdType::kAnimationPrevious);
  EXPECT_EQ(animations.GetAnimation(), last_animation) << "and before id 0 the last";

  clock.SetMode(static_cast<Clock::ModeType>(Clock::kNumberOfModes - 1u));
  Call(RpcIdType::kClockModeNext);
  EXPECT_EQ(clock.GetMode(), static_cast<Clock::ModeType>(0u))
      << "after the last regional mode comes the first";

  animations.SetAnimation(animation_before);
  clock.SetMode(mode_before);
}

/*!
 * Test that ids that are no procedure - 0, one past the last, one that does not fit a byte - and
 * a call without an id leave the display unchanged.
 */
TEST_F(MsgCmdParserTest, RunsNothingOnAnUnknownProcedure) {
  Display const& display{Display::GetInstance()};
  Pixel const color_before{display.GetColor()};
  uint8_t const brightness_before{display.GetBrightness()};
  bool const enabled_before{display.IsEnabled()};

  // 0 is no procedure, the count is one past the last, and 300 does not fit the option's uint8.
  Call(0u);
  Call(utl::to_underlying(RpcIdType::kNumberOfProcedures));
  Call(300u);
  Send(CommandType::kRemoteProcedureCall, "");

  EXPECT_TRUE(IsColor(display.GetColor(), color_before.GetRed(), color_before.GetGreen(),
                      color_before.GetBlue()) &&
              (display.GetBrightness() == brightness_before) &&
              (display.IsEnabled() == enabled_before))
      << "an id that is no procedure changes nothing";
}

/*!
 * Test that the brightness command sets the brightness asked for, and switches the automatic and
 * the gamma correction, which leave it alone.
 */
TEST_F(MsgCmdParserTest, SetsTheBrightnessOnADisplayBrightnessCommand) {
  Display& display{Display::GetInstance()};
  uint8_t const brightness_before{display.GetBrightness()};
  bool const automatic_before{display.GetBrightnessUseAutomatic()};
  bool const gamma_before{display.GetBrightnessUseGammaCorrection()};

  display.SetBrightnessUseAutomatic(false);
  display.SetBrightnessUseGammaCorrection(false);
  Send(CommandType::kDisplayBrightness, "-B77");
  EXPECT_EQ(display.GetBrightness(), 77u) << "-B sets the brightness asked for";

  Send(CommandType::kDisplayBrightness, "-A1 -G1");
  EXPECT_TRUE(display.GetBrightnessUseAutomatic()) << "-A1 has it follow the light sensor";
  EXPECT_TRUE(display.GetBrightnessUseGammaCorrection()) << "-G1 has it gamma corrected";
  EXPECT_EQ(display.GetBrightness(), 77u) << "neither touches the brightness asked for";

  Send(CommandType::kDisplayBrightness, "-A0 -G0");
  EXPECT_TRUE(!display.GetBrightnessUseAutomatic() && !display.GetBrightnessUseGammaCorrection())
      << "and 0 switches each of them off";

  display.SetBrightness(brightness_before);
  display.SetBrightnessUseAutomatic(automatic_before);
  display.SetBrightnessUseGammaCorrection(gamma_before);
}

/*!
 * Test that the pixel command lights and turns off one pixel by its index, and that a write
 * without an index, behind a refused one or past the last lights no pixel.
 */
TEST_F(MsgCmdParserTest, WritesOnePixelOnADisplayPixelCommand) {
  Display& display{Display::GetInstance()};

  display.Clear();
  Send(CommandType::kDisplayPixel, "-I12 -S1");
  EXPECT_TRUE(display.GetPixel(Display::IndexType{12u}))
      << "-I and -S1 light the pixel of the index";
  EXPECT_TRUE(!display.GetPixel(Display::IndexType{11u}) &&
              !display.GetPixel(Display::IndexType{13u}))
      << "and that one alone";
  Send(CommandType::kDisplayPixel, "-I12 -S0");
  EXPECT_TRUE(display.IsCleared()) << "-S0 turns it off again";

  // Without an -I that was taken, -S has no pixel to write: the one of a refused -I was
  // pixel 0, which is how 4 -I300 -S1 came to light it.
  Send(CommandType::kDisplayPixel, "-S1");
  EXPECT_TRUE(display.IsCleared()) << "-S without -I writes nothing";
  Send(CommandType::kDisplayPixel, "-I300 -S1");
  EXPECT_TRUE(display.IsCleared()) << "and neither does -S behind an -I that was refused";

  // One past the last pixel: refused, and nothing written - not the last pixel, not pixel 0.
  Send(CommandType::kDisplayPixel, Option('I', DISPLAY_NUMBER_OF_PIXELS) + " -S1");
  EXPECT_TRUE(display.IsCleared()) << "an index off the display writes nothing";
}

/*!
 * Test that the animation command sets the animation's selection, mode, speed and favourites, and
 * refuses for each what it must: an id or a mode past the last, a speed behind a refused id, id 0
 * as a favourite and taking out the last favourite.
 */
TEST_F(MsgCmdParserTest, SelectsAndTunesAnAnimationOnItsCommand) {
  Animations& animations{Animations::GetInstance()};
  Animations::AnimationIdType const animation_before{animations.GetAnimation()};
  Animations::ModeType const mode_before{animations.GetMode()};
  std::array<uint8_t, Animations::kNumberOfAnimations> cycles_before{};
  std::array<bool, Animations::kNumberOfAnimations> favourites_before{};

  for (uint8_t id{0u}; id < Animations::kNumberOfAnimations; id++) {
    cycles_before[id] = animations.GetTaskCycle(static_cast<Animations::AnimationIdType>(id));
    favourites_before[id] = animations.IsFavourite(static_cast<Animations::AnimationIdType>(id));
  }

  Animations::AnimationIdType const first{FirstAnimation()};
  auto const last{static_cast<Animations::AnimationIdType>(Animations::kNumberOfAnimations - 1u)};
  unsigned const first_id{utl::to_underlying(first)};
  unsigned const last_id{utl::to_underlying(last)};

  Send(CommandType::kAnimation, Option('A', first_id));
  EXPECT_EQ(animations.GetAnimation(), first) << "-A selects the animation";
  Send(CommandType::kAnimation, Option('A', Animations::kNumberOfAnimations));
  EXPECT_EQ(animations.GetAnimation(), first) << "an id past the last is refused";

  Send(CommandType::kAnimation, Option('M', utl::to_underlying(Animations::ModeType::kSequence)));
  EXPECT_EQ(animations.GetMode(), Animations::ModeType::kSequence) << "-M sets the mode";
  Send(CommandType::kAnimation, Option('M', Animations::kNumberOfModes));
  EXPECT_EQ(animations.GetMode(), Animations::ModeType::kSequence)
      << "a mode past the last is refused";

  // -S speaks speed, the scheduler cycles; 255 is the fastest, a cycle of one.
  Send(CommandType::kAnimation, "-S255");
  EXPECT_EQ(animations.GetTaskCycle(first), 1u)
      << "-S without -A sets the speed of the selected animation";
  Send(CommandType::kAnimation, Option('A', last_id) + " -S1");
  EXPECT_TRUE((animations.GetAnimation() == last) && (animations.GetTaskCycle(last) == UINT8_MAX))
      << "-S with -A sets the speed of that one";
  EXPECT_EQ(animations.GetTaskCycle(first), 1u) << "and leaves the one selected before alone";
  Send(CommandType::kAnimation, Option('A', Animations::kNumberOfAnimations) + " -S255");
  EXPECT_EQ(animations.GetTaskCycle(last), UINT8_MAX)
      << "-S behind a refused -A is refused with it";

  Send(CommandType::kAnimation, Option('A', first_id) + " -F1");
  EXPECT_TRUE(animations.IsFavourite(first)) << "-F1 makes the animation a favourite";
  Send(CommandType::kAnimation, "-A0 -F1");
  EXPECT_FALSE(animations.IsFavourite(Animations::AnimationIdType::kNone))
      << "id 0 cannot be a favourite";

  // Down to the one favourite, which the modes that pick among them could not do without.
  for (uint8_t id{0u}; id < Animations::kNumberOfAnimations; id++) {
    auto const animation{static_cast<Animations::AnimationIdType>(id)};
    if (animation != first) {
      animations.SetFavourite(animation, false);
    }
  }
  Send(CommandType::kAnimation, Option('A', first_id) + " -F0");
  EXPECT_TRUE(animations.IsFavourite(first)) << "the last favourite cannot be taken out";

  // Every favourite on first, so that taking the extra ones out never meets the last.
  for (uint8_t id{1u}; id < Animations::kNumberOfAnimations; id++) {
    animations.SetFavourite(static_cast<Animations::AnimationIdType>(id), true);
  }
  for (uint8_t id{0u}; id < Animations::kNumberOfAnimations; id++) {
    auto const animation{static_cast<Animations::AnimationIdType>(id)};
    if (!favourites_before[id]) {
      animations.SetFavourite(animation, false);
    }
    animations.SetTaskCycle(animation, cycles_before[id]);
  }
  animations.SetMode(mode_before);
  animations.SetAnimation(animation_before);
}

/*!
 * Test that the date and the text command each reach their own overlay and leave the others
 * alone: the three parsers share all of their code but the accessors, which is where a copy
 * would go wrong. The options themselves are the temperature overlay's case.
 */
TEST_F(MsgCmdParserTest, SendsEachOverlayCommandToItsOwnOverlay) {
#if OVERLAYS_SUPPORT_DATE && OVERLAYS_SUPPORT_TEMPERATURE && OVERLAYS_SUPPORT_TEXT
  Overlays& overlays{Overlays::GetInstance()};
  auto const date_period_before{overlays.GetDatePeriodInMinutes()};
  auto const text_period_before{overlays.GetTextPeriodInMinutes()};
  auto const temperature_period_before{overlays.GetTemperaturePeriodInMinutes()};
  auto const date_endurance_before{overlays.GetDateEnduranceInSeconds()};
  std::string const text_before = overlays.GetTextText();

  overlays.SetDatePeriodInMinutes(1u);
  overlays.SetTextPeriodInMinutes(1u);
  overlays.SetTemperaturePeriodInMinutes(1u);

  Send(CommandType::kOverlayDate, "-P20 -E9");
  EXPECT_TRUE((overlays.GetDatePeriodInMinutes() == 20u) &&
              (overlays.GetDateEnduranceInSeconds() == 9u))
      << "the date command sets the date overlay";
  EXPECT_TRUE((overlays.GetTextPeriodInMinutes() == 1u) &&
              (overlays.GetTemperaturePeriodInMinutes() == 1u))
      << "and neither of the other two";

  Send(CommandType::kOverlayText, "-P30 -THallo Welt");
  EXPECT_EQ(overlays.GetTextPeriodInMinutes(), 30u) << "the text command sets the text overlay";
  EXPECT_EQ(std::string(overlays.GetTextText()), "Hallo Welt")
      << "-T sets its text, spaces and all";
  EXPECT_TRUE((overlays.GetDatePeriodInMinutes() == 20u) &&
              (overlays.GetTemperaturePeriodInMinutes() == 1u))
      << "and neither of the other two";

  overlays.SetDatePeriodInMinutes(date_period_before);
  overlays.SetDateEnduranceInSeconds(date_endurance_before);
  overlays.SetTextPeriodInMinutes(text_period_before);
  overlays.SetTemperaturePeriodInMinutes(temperature_period_before);
  overlays.SetTextText(text_before.c_str(), static_cast<Overlays::LengthType>(text_before.size()));
#endif
}

/*!
 * Test that every option of the showpiece overlay's command sets its value, that the values it
 * refuses leave the one before, that its switch turns it on and off, and that procedure 41 shows
 * it.
 */
TEST_F(MsgCmdParserTest, SetsTheShowpieceOverlayOnItsCommand) {
#if OVERLAYS_SUPPORT_SHOWPIECE
  Overlays& overlays{Overlays::GetInstance()};
  overlays.ResetToDefaults();

  Send(CommandType::kOverlayShowpiece, "-H20 -N15 -M3 -D4 -V5 -E8 -S100 -K1");
  EXPECT_TRUE((overlays.GetShowpieceHour() == 20u) && (overlays.GetShowpieceMinute() == 15u))
      << "-H and -N set the time it starts at";
  EXPECT_TRUE((overlays.GetShowpieceMonth() == 3u) && (overlays.GetShowpieceDay() == 4u))
      << "-M and -D set the date it is limited to";
  EXPECT_EQ(overlays.GetShowpieceValidInDays(), 5u) << "-V sets the days it goes on for";
  EXPECT_EQ(overlays.GetShowpieceEnduranceInSeconds(), 8u) << "-E sets the endurance";
  EXPECT_EQ(overlays.GetShowpieceSpeed(), 100u) << "-S sets the speed of the piece";
  EXPECT_EQ(overlays.GetShowpiecePiece(), Showpiece::PieceType::kRainbow) << "-K sets the piece";

  Send(CommandType::kOverlayShowpiece, "-H24 -N60 -E0 -K3");
  EXPECT_TRUE((overlays.GetShowpieceHour() == 20u) && (overlays.GetShowpieceMinute() == 15u))
      << "a time that is none of a day is refused";
  EXPECT_EQ(overlays.GetShowpieceEnduranceInSeconds(), 8u) << "and so is an endurance of 0";
  EXPECT_EQ(overlays.GetShowpiecePiece(), Showpiece::PieceType::kRainbow)
      << "and so is a piece there is none of";

  Call(RpcIdType::kOverlayShowpieceShow);
  EXPECT_EQ(overlays.GetState(), Overlays::StateType::kShow) << "procedure 41 shows it now";
  Send(CommandType::kOverlayShowpiece, "-A0");
  EXPECT_FALSE(overlays.GetShowpieceIsActive()) << "-A0 switches the overlay off";
  Send(CommandType::kOverlayShowpiece, "-A1");
  EXPECT_TRUE(overlays.GetShowpieceIsActive()) << "and -A1 on";

  overlays.ResetToDefaults();
#endif
}

/*!
 * Test that the text of the text overlay ends where the next option starts, without the space in
 * front of it, and that the option behind it is read: the text used to keep that space, so
 * `7 -THallo -A1` showed `Hallo ` with a blank column scrolling behind it.
 */
TEST_F(MsgCmdParserTest, TakesATextWithoutTheSpaceBeforeTheNextOption) {
#if OVERLAYS_SUPPORT_TEXT
  Overlays& overlays{Overlays::GetInstance()};
  std::string const text_before = overlays.GetTextText();
  bool const is_active_before{overlays.GetTextIsActive()};
  overlays.SetTextIsActive(false);

  Send(CommandType::kOverlayText, "-THallo  -A1");
  EXPECT_EQ(std::string(overlays.GetTextText()), "Hallo") << "the text ends before its spaces";
  EXPECT_TRUE(overlays.GetTextIsActive()) << "and the option behind it is read";

  overlays.SetTextIsActive(is_active_before);
  overlays.SetTextText(text_before.c_str(), static_cast<Overlays::LengthType>(text_before.size()));
#endif
}

/*!
 * Test that a text from the web socket, which is UTF-8, reaches the overlay in the firmware's
 * Latin-1: the three letters the fonts carry beyond ASCII as their one byte each, a euro sign,
 * which Latin-1 has no byte for, as a question mark, and a stray continuation and a cut-off
 * sequence each as one question mark too, without taking the letters after them along.
 * It goes through WebFrontend::InjectCommand() and the port, the way a browser's frame goes. The
 * port used to decode UTF-8 itself in the simulator and not on the hardware, so this passed here
 * while an umlaut from the page arrived on a clock as two bytes without a glyph.
 */
TEST_F(MsgCmdParserTest, TakesAWebCommandInLatin1) {
#if WEB_FRONTEND_SUPPORT && OVERLAYS_SUPPORT_TEXT
  Overlays& overlays{Overlays::GetInstance()};
  std::string const text_before = overlays.GetTextText();
  Communication& communication{Communication::GetInstance()};

  // Split around the escapes, so no letter after one is read as a further hex digit.
  std::string const frame{
      "7 -TGr\xC3\xBC\xC3\x9F"
      "e 25\xC2\xB0 \xE2\x82\xAC \x80"
      "a \xC3"};
  WebFrontend::InjectCommand(utl::string_view{frame.data(), frame.size()});
  communication.Task();
  communication.Task();
  EXPECT_EQ(std::string(overlays.GetTextText()),
            "Gr\xFC\xDF"
            "e 25\xB0 ? ?a ?")
      << "a text from the web socket arrives as Latin-1";

  overlays.SetTextText(text_before.c_str(), static_cast<Overlays::LengthType>(text_before.size()));
#endif
}

/*!
 * Test that each id runs its own procedure, for the procedures whose targets have cases of their
 * own - the overlays, the animations, the supply, the store - reached through the command line
 * rather than called. Each is read by the effect that procedure has and no other one would. The
 * restart is left out: the simulator refuses it, and a refusal is only answered.
 */
TEST_F(MsgCmdParserTest, RunsEachProcedureOnItsTarget) {
  Display& display{Display::GetInstance()};
  Animations& animations{Animations::GetInstance()};
  Overlays& overlays{Overlays::GetInstance()};
  Illuminance& illuminance{Illuminance::GetInstance()};

  Clock::GetInstance().SetMode(Clock::ModeType::kWessi);
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kNone);
  display.Enable();
  PixelBufferType const clock_face{ShowClockFace(10u, 4u)};

  Call(RpcIdType::kDisplayTest);
  bool every_pixel_lit{true};
  for (uint8_t index{0u}; index < DISPLAY_NUMBER_OF_PIXELS; index++) {
    every_pixel_lit = every_pixel_lit && display.GetPixel(index);
  }
  EXPECT_TRUE(every_pixel_lit) << "the display test lights every pixel";
  Call(RpcIdType::kDisplayClear);
  EXPECT_TRUE(display.IsCleared()) << "the clear turns every pixel off";
  Pixels::GetInstance().ClearDirty();
  Call(RpcIdType::kDisplayShow);
  EXPECT_TRUE(Pixels::GetInstance().IsDirty()) << "the show marks the buffer to be sent";

  Call(RpcIdType::kClockRefresh);
  animations.SetAnimation(FirstAnimation());
  Call(RpcIdType::kAnimationStart);
  EXPECT_EQ(animations.GetState(), Animations::StateType::kPending)
      << "the animation start runs the selected animation";
  Call(RpcIdType::kAnimationAbort);
  EXPECT_TRUE((animations.GetState() == Animations::StateType::kIdle) &&
              ArePixelsEqual(ReadPixels(), clock_face))
      << "and the abort ends it on the clock face";
  animations.SetAnimation(Animations::AnimationIdType::kNone);

#if OVERLAYS_SUPPORT_DATE
  bool const date_active_before{overlays.GetDateIsActive()};
  overlays.SetDateIsActive(true);
  Call(RpcIdType::kOverlayDateShow);
  EXPECT_EQ(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "the date overlay shows on demand";
  Call(RpcIdType::kOverlayAbort);
  overlays.SetDateIsActive(date_active_before);
#endif
#if OVERLAYS_SUPPORT_TEXT
  bool const text_active_before{overlays.GetTextIsActive()};
  overlays.SetTextIsActive(true);
  Call(RpcIdType::kOverlayTextShow);
  EXPECT_EQ(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "the text overlay shows on demand";
  Call(RpcIdType::kOverlayAbort);
  overlays.SetTextIsActive(text_active_before);
#endif
  // The temperature overlay is refused while the clock chip has no reading, which the
  // simulator's never has; the case for that is OverlaysTest's.
  Call(RpcIdType::kOverlayTemperatureShow);
  EXPECT_NE(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "and the temperature overlay not without a reading";

  // Each bound from what the sensor reads at the moment of the call.
  BH1750::IlluminanceType const illuminance_before{BH1750::GetSimulatedIlluminance()};
  auto const calibration_before{illuminance.GetCalibrationValues()};
  BH1750::SetSimulatedIlluminance(321u);
  Call(RpcIdType::kIlluminanceCalibrationMaxValue);
  BH1750::SetSimulatedIlluminance(12u);
  Call(RpcIdType::kIlluminanceCalibrationMinValue);
  EXPECT_EQ(illuminance.GetCalibrationValuesMaxValue(), 321u)
      << "the bright bound is what the sensor read then";
  EXPECT_EQ(illuminance.GetCalibrationValuesMinValue(), 12u) << "and the dark bound too";
  illuminance.SetCalibrationValuesMaxValue(calibration_before.max_value);
  illuminance.SetCalibrationValuesMinValue(calibration_before.min_value);
  BH1750::SetSimulatedIlluminance(illuminance_before);

  // The supply is asked for and switched over the ticks after, the order PowerTest checks;
  // here the two asks only have to arrive.
  if (Power::IsSwitchFitted()) {
    Call(RpcIdType::kPowerOff);
    Pixels::GetInstance().ClearDirty();
    Power::GetInstance().Task();
    EXPECT_FALSE(Power::IsSupplyOn()) << "the power off cuts the supply";
    Call(RpcIdType::kPowerOn);
    Power::GetInstance().Task();
    EXPECT_TRUE(Power::IsSupplyOn()) << "and the power on brings it back";
    display.ResumeOutput();
  }

  /*
   * The store last: it is a file in the working directory, written the way the persistence
   * cases write it. A setting saved through the command line has to come back from the store,
   * and the reset has to put the setting back and leave nothing in the store to load.
   */
  uint8_t const brightness_before{display.GetBrightness()};
  display.SetBrightness(77u);
  Call(RpcIdType::kSettingsSave);
  display.SetBrightness(10u);
  EXPECT_TRUE(persistence::Load().IsOk() && (display.GetBrightness() == 77u))
      << "the save writes the settings to the store";
  Call(RpcIdType::kSettingsReset);
  EXPECT_EQ(display.GetBrightness(), 255u) << "the reset puts the settings back to a new clock's";
  EXPECT_EQ(persistence::Load(), StorageError::kNotFound) << "and empties the store";
  display.SetBrightness(brightness_before);
  display.Clear();

  // The restart's refusal, asked directly, beside the rest of what only a board can do.
  System& system{System::GetInstance()};
  EXPECT_TRUE((system.Restart() == SystemError::kUnsupported) &&
              (system.SetNetworkCredentials("Home", "homepass") == SystemError::kUnsupported) &&
              (system.SetConsolePassword("hunter2") == SystemError::kUnsupported) &&
              (system.GetFreeMemoryInKibibytes().status() == SystemError::kUnsupported))
      << "the simulator refuses what only a board can do as unsupported";
}

}  // namespace
