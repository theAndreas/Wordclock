// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Display/display_current_limit_test.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_DISPLAY_DISPLAY_CURRENT_LIMIT_FIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_DISPLAY_DISPLAY_CURRENT_LIMIT_FIXTURE_H_

#include <gtest/gtest.h>

#include "Display.h"
#include "Display/display_current_limit.h"
#include "DisplayManager.h"
#include "Pixels.h"
#include "test/support/clock_face.h"

/*
 * Every test starts from a white clock face, and ends there, for a run of every test in one
 * process.
 */
class DisplayCurrentLimitTest : public testing::Test {
 protected:
  void SetUp() override { StartFromWhiteClockFace(); }

  void TearDown() override { StartFromWhiteClockFace(); }

  static constexpr uint32_t kBudgetMicroAmps{
      static_cast<uint32_t>(DISPLAY_CURRENT_LIMIT_BUDGET_MILLI_AMPS) * 1000u};
  static constexpr uint16_t kWhiteChannelSum{display_current_limit::ToChannelSum(255u, 255u, 255u)};
  static constexpr uint16_t kRedChannelSum{display_current_limit::ToChannelSum(255u, 0u, 0u)};

  // The master the strip is carrying, which is where the cap lives - not the setting, which
  // GetBrightness() answers and which the cap deliberately leaves alone.
  static uint8_t GetMaster() { return Pixels::GetInstance().GetBrightness(); }

  // What the strip would draw with a given master, in microamps. The idle current does not
  // scale: a WS2812 held dark by the master still draws it.
  static uint32_t ToCurrentMicroAmps(uint8_t lit_pixels, uint16_t channel_sum, uint8_t master) {
    uint32_t const idle{display_current_limit::GetIdleCurrentMicroAmps(PIXELS_NUMBER_OF_LEDS)};
    uint32_t const at_full{display_current_limit::GetCurrentAtFullBrightnessMicroAmps(
        PIXELS_NUMBER_OF_LEDS, lit_pixels, channel_sum)};

    return idle + ((at_full - idle) * master / 256u);
  }

  /*
   * White, enabled, and a clock face on the display - what every test starts from. The
   * real-time clock shows the same time, as the task reads it there: on another time it would
   * draw that time's words instead.
   */
  static void StartFromWhiteClockFace() {
    Display& display{Display::GetInstance()};

    display.Enable();
    display.ResetColor();
    SetTime(10u, 4u, 0u);
    DrawClockFace(10u, 4u);
    DisplayManager::GetInstance().Task();
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_DISPLAY_DISPLAY_CURRENT_LIMIT_FIXTURE_H_
