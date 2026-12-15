// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The speed/cycle round trip, and when and in which order the scheduler runs a task.

#include "Scheduler.h"

#include <gtest/gtest.h>

#include "Animations.h"
#include "BH1750.h"
#include "ColorCycle.h"
#include "Display.h"
#include "Illuminance.h"
#include "NightSwitch.h"
#include "Persistence/persistence.h"
#include "Pixels.h"
#include "Power.h"
#include "sim/SerialShim.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Scheduler/SchedulerFixture.h"
#include "test/support/printers.h"
#include "utl/string_view.h"

namespace {

/*
 * Only the round trip. That speed 1 maps to cycle 255 and speed 255 to cycle 1 is
 * asserted at compile time in Scheduler.h, so repeating those points here would test
 * the compiler rather than the code.
 */
TEST_F(SchedulerTest, ConvertsEverySpeedToACycleAndBack) {
  for (unsigned int speed{0u}; speed <= UINT8_MAX; speed++) {
    uint8_t const original_speed{static_cast<uint8_t>(speed)};
    uint8_t const cycle{Scheduler::ConvertSpeedToTaskCycle(original_speed)};
    EXPECT_EQ(Scheduler::ConvertTaskCycleToSpeed(cycle), original_speed)
        << "speed and task cycle conversion must round-trip";
  }
}

// A cycle of five, from the scheduler's first tick, on which every task is due.
TEST_F(SchedulerTest, RunsATaskFirstThenEveryCycle) {
  uint8_t const task_cycle_before{ColorCycle::GetInstance().GetTaskCycle()};
  Scheduler scheduler;

  StartColourCycle(5u);
  uint8_t const hue{ColorCycle::GetInstance().GetHue()};

  Tick(scheduler, 1u);
  EXPECT_EQ(RunsSince(hue), 1u) << "every task is due on the scheduler's first tick";
  Tick(scheduler, 4u);
  EXPECT_EQ(RunsSince(hue), 1u) << "and not again before its cycle has passed";
  Tick(scheduler, 1u);
  EXPECT_EQ(RunsSince(hue), 2u) << "but on the fifth tick after, with a cycle of five";
  Tick(scheduler, 10u);
  EXPECT_EQ(RunsSince(hue), 4u) << "and on every fifth after that";

  StopColourCycle(task_cycle_before);
}

/*
 * The cycle is read when the task runs, not on every tick, so a period already begun is
 * finished at the old length - what the slider of a front end changes is the next period.
 */
TEST_F(SchedulerTest, TakesANewCycleOnTheNextRun) {
  uint8_t const task_cycle_before{ColorCycle::GetInstance().GetTaskCycle()};
  Scheduler scheduler;

  StartColourCycle(5u);
  uint8_t const hue{ColorCycle::GetInstance().GetHue()};
  Tick(scheduler, 1u);

  ColorCycle::GetInstance().SetTaskCycle(2u);
  Tick(scheduler, 4u);
  EXPECT_EQ(RunsSince(hue), 1u) << "a shorter cycle does not cut short the period already begun";
  Tick(scheduler, 1u);
  EXPECT_EQ(RunsSince(hue), 2u) << "which ends at its old length";
  Tick(scheduler, 4u);
  EXPECT_EQ(RunsSince(hue), 4u) << "and the new cycle counts from there";

  StopColourCycle(task_cycle_before);
}

// Switched off two ticks into a period and on again, which must not wait out its rest.
TEST_F(SchedulerTest, SwitchesATaskOffAtCycleZero) {
  uint8_t const task_cycle_before{ColorCycle::GetInstance().GetTaskCycle()};
  Scheduler scheduler;

  StartColourCycle(5u);
  uint8_t const hue{ColorCycle::GetInstance().GetHue()};
  Tick(scheduler, 1u);

  ColorCycle::GetInstance().SetTaskCycle(0u);
  Tick(scheduler, 20u);
  EXPECT_EQ(RunsSince(hue), 1u) << "a cycle of zero does not run the task at all";

  // Two ticks into the old period of five when it was switched off. Kept, the remainder
  // would hold the task back three more ticks.
  ColorCycle::GetInstance().SetTaskCycle(5u);
  Tick(scheduler, 1u);
  EXPECT_EQ(RunsSince(hue), 2u) << "and switched back on, the task runs on the very next tick";

  StopColourCycle(task_cycle_before);
}

// The sensor before the display manager, so the automatic works on this tick's reading: a
// room that went dark is dimmed for on the tick it is measured, not on the next.
TEST_F(SchedulerTest, ReadsTheSensorBeforeTheBrightness) {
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

// The colour cycle after the night switch: on the tick the night switches the display off, a
// cycle stepping after it would mark a buffer for a display that is meant to be dark.
TEST_F(SchedulerTest, LetsTheNightGoBeforeTheColourCycle) {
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
  night_switch.SetNightBrightness(0u);  // the night switches the display off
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

// The persistence after everything that may change a setting: a command that arrives over the
// line is saved on the tick it is carried out, not one cycle of the persistence later.
TEST_F(SchedulerTest, SavesWhatATickChanged) {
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

}  // namespace
