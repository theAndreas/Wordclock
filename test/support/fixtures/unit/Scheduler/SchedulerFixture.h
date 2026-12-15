// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Scheduler/SchedulerTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SCHEDULER_SCHEDULERFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SCHEDULER_SCHEDULERFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include "ColorCycle.h"
#include "Display.h"
#include "NightSwitch.h"
#include "Scheduler.h"
#include "test/support/clock_face.h"

// The scheduler's tally and ticks, which its tests share.
class SchedulerTest : public testing::Test {
 protected:
  /*
   * How often the colour cycle's task ran since the hue was `from`: it steps the hue by one per
   * run and does nothing else a case could count, which makes it the scheduler's tally here. The
   * byte wraps with the hue, so the difference stays right across 255.
   */
  static uint8_t RunsSince(uint8_t from) {
    return static_cast<uint8_t>(ColorCycle::GetInstance().GetHue() - from);
  }

  static void Tick(Scheduler& scheduler, unsigned ticks) {
    for (unsigned tick{0u}; tick < ticks; tick++) {
      scheduler.Task();
    }
  }

  /*
   * A lit face, the night switch out of the way and the colour cycle running at `cycle`: the
   * cycle stands still on a dark display, and a night starting in the middle of a case would
   * darken it. Every module's task runs on these ticks, the persistence's included, which writes
   * the store the way the persistence cases do.
   */
  static void StartColourCycle(uint8_t cycle) {
    NightSwitch::GetInstance().SetIsActive(false);
    Display::GetInstance().Enable();
    SetTime(10u, 0u, 0u);
    DrawClockFace(10u, 0u);
    ColorCycle::GetInstance().SetTaskCycle(cycle);
    ColorCycle::GetInstance().SetIsActive(true);
  }

  static void StopColourCycle(uint8_t task_cycle_before) {
    ColorCycle::GetInstance().SetIsActive(false);
    ColorCycle::GetInstance().SetTaskCycle(task_cycle_before);
    Display::GetInstance().Clear();
  }

  /*
   * One tick of a fresh scheduler, for the tests of the order of the tasks within a tick, which
   * TriggerTasks() gives a reason for at each place it matters. Every task is due on a
   * scheduler's first tick, so a single Task() runs every one of them in that order, and nothing
   * but the order decides which of them sees what the other did.
   */
  static void TickAll() {
    Scheduler scheduler;
    scheduler.Task();
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SCHEDULER_SCHEDULERFIXTURE_H_
