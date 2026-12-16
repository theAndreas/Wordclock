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

/*!
 * Test that every speed converts to a task cycle and back to itself; only the round trip. That
 * speed 1 maps to cycle 255 and speed 255 to cycle 1 is asserted at compile time in Scheduler.h,
 * so repeating those points here would test the compiler rather than the code.
 */
TEST_F(SchedulerTest, ConvertsEverySpeedToACycleAndBack) {
  for (unsigned int speed{0u}; speed <= UINT8_MAX; speed++) {
    uint8_t const original_speed{static_cast<uint8_t>(speed)};
    uint8_t const cycle{Scheduler::ConvertSpeedToTaskCycle(original_speed)};
    EXPECT_EQ(Scheduler::ConvertTaskCycleToSpeed(cycle), original_speed)
        << "speed and task cycle conversion must round-trip";
  }
}

/*!
 * Test that a task with a cycle of five runs on the scheduler's first tick, on which every task
 * is due, and then on every fifth tick.
 *
 * - The first tick: one run.
 * - Four ticks more: still one.
 * - The fifth tick after the first: two.
 * - Ten ticks more: four.
 */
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

/*!
 * Test that a new cycle takes effect on the next run: the cycle is read when the task runs, not on
 * every tick, so a period already begun is finished at the old length - what the slider of a front
 * end changes is the next period.
 *
 * - A cycle of five, run on the first tick, then shortened to two.
 * - Four ticks more: no run, the period of five is not cut short.
 * - The fifth tick: the run that ends it.
 * - Four ticks more: two runs, at the new cycle of two.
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

/*!
 * Test that a cycle of zero switches a task off, and that a task switched off two ticks into a
 * period and on again runs on the very next tick rather than waiting out the rest of the period.
 *
 * - A cycle of five, run on the first tick, then set to zero.
 * - Twenty ticks: no run.
 * - A cycle of five again, then one tick: a run.
 */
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
