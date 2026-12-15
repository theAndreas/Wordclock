// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/NightSwitch/NightSwitchTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_NIGHTSWITCH_NIGHTSWITCHFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_NIGHTSWITCH_NIGHTSWITCHFIXTURE_H_

#include <gtest/gtest.h>

#include "Clock.h"
#include "Display.h"
#include "NightSwitch.h"
#include "Pixels.h"
#include "Power.h"
#include "test/support/clock_face.h"

/*
 * Every test starts from a lit clock face with the supply up, and ends with the night switch off,
 * the supply back and the clock face lit again, for a run of every test in one process.
 */
class NightSwitchTest : public testing::Test {
 protected:
  void SetUp() override { StartFromRunningClock(); }

  void TearDown() override {
    TickBothAt(6u, 0u);
    NightSwitch::GetInstance().SetIsActive(false);
    StartFromRunningClock();
  }

  // One tick of the night switch at a given time. Its own task rather than the scheduler's,
  // because what is being checked is the edge and not the cycle counting that reaches it.
  static void TickAt(uint8_t hour, uint8_t minute) {
    SetTime(hour, minute, 0u);
    NightSwitch::GetInstance().Task();
  }

  /*
   * A tick of both tasks, the way the scheduler runs them, with the render in between that
   * Power waits for. The tests about the supply need it: the night switch only asks, and a
   * test that ran the one task would watch a rail that never moves.
   */
  static void TickBothAt(uint8_t hour, uint8_t minute) {
    SetTime(hour, minute, 0u);
    NightSwitch::GetInstance().Task();
    Pixels::GetInstance().ClearDirty();
    Power::GetInstance().Task();
  }

  // A lit clock face with the supply up and the sequence idle, which is where every test
  // starts.
  static void StartFromRunningClock() {
    Display& display{Display::GetInstance()};

    StartFromADefaultDisplay();
    display.SetBrightness(120u);
    EXPECT_TRUE(Clock::GetInstance().SetTime(10u, 5u).IsOk()) << "test clock time must be accepted";
    EXPECT_TRUE(display.Show().IsOk()) << "the clock face must reach the strip";
    Pixels::GetInstance().ClearDirty();
  }

  /* The window this module was given a default for, and the one the tests all use. */
  static void UseNightWindow(uint8_t night_brightness) {
    NightSwitch& night_switch{NightSwitch::GetInstance()};

    night_switch.SetStartHour(23u);
    night_switch.SetStartMinute(0u);
    night_switch.SetEndHour(6u);
    night_switch.SetEndMinute(0u);
    night_switch.SetNightBrightness(night_brightness);
    night_switch.SetIsActive(true);
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_NIGHTSWITCH_NIGHTSWITCHFIXTURE_H_
