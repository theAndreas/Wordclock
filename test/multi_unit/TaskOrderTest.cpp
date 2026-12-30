// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The order of the tasks within a tick, which decides what each module sees of another's work.

#include <gtest/gtest.h>
#include <stdint.h>

#include "Animations.h"
#include "BH1750.h"
#include "ColorCycle.h"
#include "Display.h"
#include "Illuminance.h"
#include "NightSwitch.h"
#include "Overlays.h"
#include "Persistence/persistence.h"
#include "Pixels.h"
#include "Power.h"
#include "RealTimeClock.h"
#include "sim/SerialShim.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/multi_unit/TaskOrderFixture.h"
#include "test/support/picture.h"
#include "test/support/printers.h"
#include "utl/string_view.h"

namespace {

/*!
 * Test that the sensor is read before the display manager, so the automatic works on this
 * tick's reading: a room that went dark is dimmed for on the tick it is measured, not on the
 * next.
 *
 * - Full light on a lit clock face: the reference.
 * - Dark, one tick: dimmed already, and the next tick changes nothing more.
 */
TEST_F(TaskOrderTest, ReadsTheSensorBeforeTheBrightness) {
  Display& display{Display::GetInstance()};
  Illuminance& illuminance{Illuminance::GetInstance()};
  uint8_t const brightness_before{display.GetBrightness()};
  bool const automatic_before{display.GetBrightnessUseAutomatic()};
  auto const calibration_before{illuminance.GetCalibrationValues()};
  BH1750::IlluminanceType const illuminance_before{BH1750::GetSimulatedIlluminance()};

  NightSwitch::GetInstance().SetIsActive(false);
  display.Enable();
  display.SetBrightness(255u);
  display.SetBrightnessUseAutomatic(true);
  illuminance.SetCalibrationValuesMinValue(10u);
  illuminance.SetCalibrationValuesMaxValue(1000u);
  // Read off the letters of a clock face: here the brightness is folded into the colour in
  // the buffer, as DISPLAY_USE_PIXELS_DIMMING has it, rather than set on the strip.
  SetTime(10u, 0u, 0u);
  DrawClockFace(10u, 0u);
  BH1750::SetSimulatedIlluminance(1000u);
  TickAll();
  PixelBufferType const bright{ReadPixels()};
  EXPECT_TRUE(IsAnyPixelLit(bright)) << "the clock face must be lit to compare";

  BH1750::SetSimulatedIlluminance(10u);
  TickAll();
  PixelBufferType const dimmed_at_once{ReadPixels()};
  TickAll();
  EXPECT_TRUE(!ArePixelsEqual(dimmed_at_once, bright) &&
              ArePixelsEqual(dimmed_at_once, ReadPixels()))
      << "a room gone dark must be dimmed for on the tick it is measured, not one later";

  display.SetBrightnessUseAutomatic(automatic_before);
  display.SetBrightness(brightness_before);
  illuminance.SetCalibrationValuesMinValue(calibration_before.min_value);
  illuminance.SetCalibrationValuesMaxValue(calibration_before.max_value);
  BH1750::SetSimulatedIlluminance(illuminance_before);
  TickAll();
}

/*!
 * Test that the colour cycle runs after the night switch, and so does not step on the tick the
 * night switches the display off: a cycle stepping after it would mark a buffer for a display
 * that is meant to be dark.
 *
 * - The minute before the night: the display stays on.
 * - The night's first minute: the display goes off and the hue stays where it was.
 */
TEST_F(TaskOrderTest, LetsTheNightGoBeforeTheColourCycle) {
  NightSwitch& night_switch{NightSwitch::GetInstance()};
  ColorCycle& cycle{ColorCycle::GetInstance()};
  Display& display{Display::GetInstance()};
  uint8_t const task_cycle_before{cycle.GetTaskCycle()};
  NightSwitch::HourType const start_hour_before{night_switch.GetStartHour()};
  NightSwitch::MinuteType const start_minute_before{night_switch.GetStartMinute()};
  NightSwitch::HourType const end_hour_before{night_switch.GetEndHour()};
  NightSwitch::MinuteType const end_minute_before{night_switch.GetEndMinute()};
  uint8_t const night_brightness_before{night_switch.GetNightBrightness()};

  Animations::GetInstance().SetAnimation(Animations::AnimationIdType::kNone);
  Animations::GetInstance().SetMode(Animations::ModeType::kFixed);
  display.ResumeOutput();
  display.Enable();
  night_switch.SetStartHour(22u);
  night_switch.SetStartMinute(0u);
  night_switch.SetEndHour(6u);
  night_switch.SetEndMinute(0u);
  night_switch.SetNightBrightness(0u);  // The night switches the display off
  cycle.SetTaskCycle(1u);
  cycle.SetIsActive(true);

  SetTime(21u, 59u, 0u);
  night_switch.SetIsActive(true);
  TickAll();
  EXPECT_TRUE(display.IsEnabled()) << "the minute before the night must leave the display on";
  uint8_t const hue{cycle.GetHue()};

  SetTime(22u, 0u, 0u);
  TickAll();
  EXPECT_FALSE(display.IsEnabled()) << "the night must switch the display off on its first tick";
  EXPECT_EQ(cycle.GetHue(), hue) << "and the colour cycle must not step on that tick";

  cycle.SetIsActive(false);
  cycle.SetTaskCycle(task_cycle_before);
  night_switch.SetIsActive(false);
  night_switch.SetStartHour(start_hour_before);
  night_switch.SetStartMinute(start_minute_before);
  night_switch.SetEndHour(end_hour_before);
  night_switch.SetEndMinute(end_minute_before);
  night_switch.SetNightBrightness(night_brightness_before);
  Power::GetInstance().SwitchSupplyOn();
  for (uint8_t tick{0u}; tick < 4u; tick++) {
    Pixels::GetInstance().ClearDirty();
    Power::GetInstance().Task();
  }
  display.ResumeOutput();
  display.Enable();
  EXPECT_TRUE(Power::IsSupplyOn() && display.IsEnabled())
      << "the case must leave the supply and the display on";
}

/*!
 * Test that the persistence runs after everything that may change a setting, so a command that
 * arrives over the line is saved on the tick it is carried out, not one cycle of the persistence
 * later.
 *
 * - The command's line, read on one tick and carried out on the next: the brightness is set.
 * - Another brightness, then a load: the store gives back the command's.
 */
TEST_F(TaskOrderTest, SavesWhatATickChanged) {
  Display& display{Display::GetInstance()};
  uint8_t const brightness_before{display.GetBrightness()};

  display.SetBrightness(100u);
  TickAll();

  // The line is read on one tick and carried out on the next, as Communication does.
  char const line[] = "3 -B77\n";
  SerialShim::GetInstance().Inject(utl::string_view{line, sizeof(line) - 1u});
  TickAll();
  TickAll();
  EXPECT_EQ(display.GetBrightness(), 77u) << "the command must have been carried out";

  display.SetBrightness(10u);
  EXPECT_TRUE(persistence::Load().IsOk() && (display.GetBrightness() == 77u))
      << "and the store must hold what it set by the end of that tick";

  display.SetBrightness(brightness_before);
  TickAll();
}

/*!
 * Test that the fireworks reach the display on the tick the overlay starts them, over the word
 * change of the same tick, and that the clock face is back once they end.
 *
 * - The last second of the year: the clock face.
 * - Midnight: a rocket on the ground, and nothing of the words.
 * - Aborted a tick later, one tick on: the clock face of the new time.
 */
TEST_F(TaskOrderTest, DrawsTheFireworksOverTheWordChange) {
  StartFromADefaultDisplay();
  Overlays& overlays{Overlays::GetInstance()};
  RealTimeClock& clock{RealTimeClock::GetInstance()};
  overlays.ResetToDefaults();

  clock.SetDate(ClockDate{2026u, 12u, 31u});
  SetTime(23u, 59u, 59u);
  TickAll();
  EXPECT_GT(CountLit(ReadPicture()), 1) << "the clock face must stand before midnight";

  clock.SetDate(ClockDate{2027u, 1u, 1u});
  SetTime(0u, 0u, 0u);
  TickAll();
  EXPECT_EQ(CountLit(ReadPicture()), 1) << "at midnight the first rocket must stand alone";
  EXPECT_EQ(ReadPicture()[9], ".....#.....") << "on the ground";

  TickAll();
  EXPECT_TRUE(overlays.Abort().IsOk()) << "the fireworks must be showing";
  TickAll();
  PixelBufferType const after{ReadPixels()};
  EXPECT_TRUE(ArePixelsEqual(after, DrawClockFace(0u, 0u)))
      << "the clock face must be back a tick after they end";
}

}  // namespace
