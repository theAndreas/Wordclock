// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The speed/cycle round trip, and when the scheduler runs a task.

#include "Scheduler.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include "ColorCycle.h"
#include "test/support/fixtures/unit/Scheduler/SchedulerFixture.h"
#include "test/support/printers.h"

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

}  // namespace
