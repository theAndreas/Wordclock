// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Power/PowerTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_POWER_POWERFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_POWER_POWERFIXTURE_H_

#include <gtest/gtest.h>

#include "Clock.h"
#include "Display.h"
#include "Pixels.h"
#include "Power.h"
#include "test/support/clock_face.h"

/*
 * Every test starts from a running clock, and ends with the supply asked back and the clock
 * running again, for a run of every test in one process.
 */
class PowerTest : public testing::Test {
 protected:
  void SetUp() override { StartFromRunningClock(); }

  void TearDown() override {
    static_cast<void>(Power::GetInstance().SwitchSupplyOn());
    Power::GetInstance().Task();
    StartFromRunningClock();
  }

  /*
   * What the application does after every pass over the tasks, and what PixelsFrame does with
   * it here: the buffer is handed over and stops being dirty. It stands in for the render
   * because the wait this feature is built around is a wait for exactly that - and none of
   * these tests has a window to do it for them.
   */
  static void RenderOnce() { Pixels::GetInstance().ClearDirty(); }

  // A clock face on a lit display, with the supply up and the sequence idle - the state every
  // test starts from.
  static void StartFromRunningClock() {
    Display& display{Display::GetInstance()};

    StartFromADefaultDisplay();
    EXPECT_TRUE(Clock::GetInstance().SetTime(10u, 5u).IsOk()) << "test clock time must be accepted";
    display.Show();
    RenderOnce();
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_POWER_POWERFIXTURE_H_
