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

#include "Display/display_current_limit.h"

#include <gtest/gtest.h>

#include "Display.h"
#include "DisplayManager.h"
#include "Pixels.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Display/display_current_limit_fixture.h"
#include "test/support/printers.h"

namespace {
/*!
 * Test that for every number of lit letters the current at the brightness the solver allows fits
 * the budget, and one more lit letter never allows more brightness than the last. It is the
 * property the class exists for, checked as a property rather than at one point.
 *
 * - Nothing lit: no limit.
 * - Every letter lit white: held back, or this budget leaves nothing to test.
 * - Every count from none to all: inside the budget, the limit never rising.
 */
TEST_F(DisplayCurrentLimitTest, FitsTheBudgetAtEveryLitCount) {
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

/*!
 * Test that the limit follows the colour, which decides as much as the count does: red asks a third
 * of what white asks at the same brightness, and on this display that is the difference between
 * fitting the budget and not. A limiter that only counted letters would hold both back equally.
 *
 * - Every letter lit: white held back harder than red.
 * - The display test, in white: capped at the white limit.
 * - Turned red: the cap lifted to the red one.
 */
TEST_F(DisplayCurrentLimitTest, FollowsTheColour) {
  uint8_t const white_limit{display_current_limit::ToBrightnessLimit(
      PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS, kWhiteChannelSum)};
  uint8_t const red_limit{display_current_limit::ToBrightnessLimit(
      PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS, kRedChannelSum)};

  EXPECT_LT(white_limit, red_limit)
      << "white must be held back harder than red on the same letters";

  Display& display{Display::GetInstance()};

  display.Test();
  EXPECT_EQ(GetMaster(), white_limit) << "a full white display must be capped at the white limit";

  display.SetColor(255u, 0u, 0u);
  EXPECT_EQ(GetMaster(), red_limit) << "and turning it red must lift the cap to the red one";
}

/*!
 * Test that a clock face that comes back after a full display is the face that went away, which
 * shows where the cap is applied. The cap rides on the strip's master, so the buffer keeps the
 * colour it was written with. Applying the cap to the colour instead would leave it a fifth darker
 * until the next task run, which is what this test would catch.
 *
 * - A clock face: uncapped.
 * - The display test: capped.
 * - The clock face drawn again and a task run: uncapped, the face exactly as it was.
 */
TEST_F(DisplayCurrentLimitTest, LeavesTheRestoredFaceAlone) {
  Display& display{Display::GetInstance()};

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
}

/*!
 * Test that a task on a dark display leaves it dark rather than write a cap into its master. The
 * master is also what `Disable()` uses, so the two must not fight over it.
 *
 * - The display test, then disable: the master at zero.
 * - A task: the master still at zero.
 * - Enable: the master at the cap rather than at full.
 */
TEST_F(DisplayCurrentLimitTest, DoesNotSwitchTheDisplayOn) {
  Display& display{Display::GetInstance()};

  display.Test();
  display.Disable();
  EXPECT_EQ(GetMaster(), 0u) << "a disabled display must have its master at zero";

  DisplayManager::GetInstance().Task();
  EXPECT_EQ(GetMaster(), 0u) << "and a task must not put a cap there instead";

  display.Enable();
  EXPECT_EQ(GetMaster(), display_current_limit::ToBrightnessLimit(
                             PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS, kWhiteChannelSum))
      << "switching back on must go through the cap rather than to full";
}

}  // namespace
