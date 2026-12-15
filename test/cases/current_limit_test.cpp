// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * That the supply's budget is what decides how bright the display may get.
 *
 * Two halves. The arithmetic is checked over the whole range of lit counts, because the property
 * that matters is not one value but that no value exceeds the budget. The rest is checked on the
 * display, because where the cap is applied decides whether a restored clock face comes back at the
 * brightness it had.
 */

#include <gtest/gtest.h>

#include "Clock.h"
#include "Display.h"
#include "Display/display_current_limit.h"
#include "DisplayManager.h"
#include "Pixels.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {
constexpr uint32_t kBudgetMicroAmps{static_cast<uint32_t>(DISPLAY_CURRENT_LIMIT_BUDGET_MILLI_AMPS) *
                                    1000u};
constexpr uint16_t kWhiteChannelSum{display_current_limit::ToChannelSum(255u, 255u, 255u)};
constexpr uint16_t kRedChannelSum{display_current_limit::ToChannelSum(255u, 0u, 0u)};

// The master the strip is carrying, which is where the cap lives - not the setting, which
// GetBrightness() answers and which the cap deliberately leaves alone.
uint8_t GetMaster() { return Pixels::GetInstance().GetBrightness(); }

// What the strip would draw with a given master, in microamps. The idle current does not
// scale: a WS2812 held dark by the master still draws it.
uint32_t ToCurrentMicroAmps(uint8_t lit_pixels, uint16_t channel_sum, uint8_t master) {
  uint32_t const idle{display_current_limit::GetIdleCurrentMicroAmps(PIXELS_NUMBER_OF_LEDS)};
  uint32_t const at_full{display_current_limit::GetCurrentAtFullBrightnessMicroAmps(
      PIXELS_NUMBER_OF_LEDS, lit_pixels, channel_sum)};

  return idle + ((at_full - idle) * master / 256u);
}

// White, enabled, and a clock face on the display - what every case here starts from. The
// real-time clock shows the same time, as the task reads it there: on another time it would
// draw that time's words instead.
void StartFromWhiteClockFace() {
  Display& display{Display::GetInstance()};

  display.Enable();
  display.ResetColor();
  SetTime(10u, 4u, 0u);
  DrawClockFace(10u, 4u);
  DisplayManager::GetInstance().Task();
}

}  // namespace

/*
 * The property the class exists for, checked as a property rather than at one point: for every
 * number of lit letters, the current at the brightness the solver allows must fit the budget,
 * and one more lit letter must never allow more brightness than the last.
 */
TEST(CurrentLimitTest, FitsTheBudgetAtEveryLitCount) {
  EXPECT_EQ(display_current_limit::ToBrightnessLimit(PIXELS_NUMBER_OF_LEDS, 0u, kWhiteChannelSum),
            display_current_limit::kNoLimit)
      << "a display with nothing lit must not be held back";
  EXPECT_LT(display_current_limit::ToBrightnessLimit(PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS,
                                                     kWhiteChannelSum),
            display_current_limit::kNoLimit)
      << "a full white display must be held back, or this budget leaves nothing to test";

  uint8_t previous{display_current_limit::kNoLimit};
  for (uint8_t lit{0u}; lit <= PIXELS_NUMBER_OF_LEDS; lit++) {
    uint8_t const limit{
        display_current_limit::ToBrightnessLimit(PIXELS_NUMBER_OF_LEDS, lit, kWhiteChannelSum)};

    EXPECT_LE(limit, previous) << "one more lit letter must never allow more brightness";
    EXPECT_LE(ToCurrentMicroAmps(lit, kWhiteChannelSum, limit), kBudgetMicroAmps)
        << "the brightness the limit allows must stay inside the budget";
    previous = limit;
  }
}

/*
 * The colour decides as much as the count does: red asks a third of what white asks at the
 * same brightness, and on this display that is the difference between fitting the budget and
 * not. A limiter that only counted letters would hold both back equally.
 */
TEST(CurrentLimitTest, FollowsTheColour) {
  uint8_t const white_limit{display_current_limit::ToBrightnessLimit(
      PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS, kWhiteChannelSum)};
  uint8_t const red_limit{display_current_limit::ToBrightnessLimit(
      PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS, kRedChannelSum)};

  EXPECT_LT(white_limit, red_limit)
      << "white must be held back harder than red on the same letters";

  Display& display{Display::GetInstance()};

  StartFromWhiteClockFace();
  display.Test();
  EXPECT_EQ(GetMaster(), white_limit) << "a full white display must be capped at the white limit";

  display.SetColor(255u, 0u, 0u);
  EXPECT_EQ(GetMaster(), red_limit) << "and turning it red must lift the cap to the red one";

  StartFromWhiteClockFace();
}

/*
 * Where the cap is applied, checked by what a restored clock face looks like. The cap rides on
 * the strip's master, so the buffer keeps the colour it was written with and a face that comes
 * back after a full display is the face that went away. Applying the cap to the colour instead
 * would leave it a fifth darker until the next task run, which is what this case would catch.
 */
TEST(CurrentLimitTest, LeavesTheRestoredFaceAlone) {
  Display& display{Display::GetInstance()};

  StartFromWhiteClockFace();
  PixelBufferType const clock_face{ReadPixels()};
  EXPECT_EQ(GetMaster(), display_current_limit::kNoLimit)
      << "a clock face on this budget must run uncapped";

  display.Test();
  EXPECT_LT(GetMaster(), display_current_limit::kNoLimit) << "the display test must be capped";

  DrawClockFace(10u, 4u);
  DisplayManager::GetInstance().Task();
  EXPECT_EQ(GetMaster(), display_current_limit::kNoLimit)
      << "the cap must lift again once the letters go";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), clock_face))
      << "and the face must come back exactly as it was";

  StartFromWhiteClockFace();
}

// The master is also what Disable() uses, so the two must not fight over it: a task on a dark
// display must leave it dark rather than write a cap into it.
TEST(CurrentLimitTest, DoesNotSwitchTheDisplayOn) {
  Display& display{Display::GetInstance()};

  StartFromWhiteClockFace();
  display.Test();
  display.Disable();
  EXPECT_EQ(GetMaster(), 0u) << "a disabled display must have its master at zero";

  DisplayManager::GetInstance().Task();
  EXPECT_EQ(GetMaster(), 0u) << "and a task must not put a cap there instead";

  display.Enable();
  EXPECT_EQ(GetMaster(), display_current_limit::ToBrightnessLimit(
                             PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS, kWhiteChannelSum))
      << "switching back on must go through the cap rather than to full";

  StartFromWhiteClockFace();
}
