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
 * Test that pixels in colours of their own are counted by the brightest of them, not by the colour
 * of the display, which none of them may have: a rainbow over a red clock would otherwise draw
 * twice what the budget was held to.
 *
 * - The display red, every letter lit in yellow: capped at the limit of yellow.
 * - One of them blue: no less, as the others are still yellow.
 * - One of them in the colour of the display, turned white: capped at the limit of white.
 */
TEST_F(DisplayCurrentLimitTest, CountsTheBrightestOfThePixelsOwnColours) {
  Display& display{Display::GetInstance()};
  uint8_t const yellow_limit{display_current_limit::ToBrightnessLimit(
      PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS,
      display_current_limit::ToChannelSum(255u, 255u, 0u))};
  uint8_t const white_limit{display_current_limit::ToBrightnessLimit(
      PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS, kWhiteChannelSum)};

  display.SetColor(255u, 0u, 0u);
  display.Clear();
  for (uint8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      EXPECT_TRUE(display.SetPixelInColor(column, row, Pixel(255u, 255u, 0u)).IsOk())
          << "every pixel of the grid must be taken";
    }
  }
  display.ApplyBrightness();
  EXPECT_EQ(GetMaster(), yellow_limit) << "the pixels are yellow, whatever the display is";

  EXPECT_TRUE(display.SetPixelInColor(0u, 0u, Pixel(0u, 0u, 255u)).IsOk()) << "on the grid";
  display.ApplyBrightness();
  EXPECT_EQ(GetMaster(), yellow_limit) << "a darker colour among them must not lift the cap";

  display.SetColor(255u, 255u, 255u);
  EXPECT_TRUE(display.SetPixel(1u, 0u).IsOk()) << "on the grid";
  display.ApplyBrightness();
  EXPECT_EQ(GetMaster(), white_limit) << "a white one among them must lower it";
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

/*!
 * Test that a limit that moves leaves the brightness as it was set: read at the output, where both
 * have arrived whichever of the two ways dims the display. Where the strip does, the limit used to
 * be written over the brightness, and a dimmed clock stood at full after the display test.
 *
 * - A clock face at a brightness of 30, then the display test: no letter brighter than before.
 * - The clock face again: as it was.
 * - Off and on again: as it was.
 */
TEST_F(DisplayCurrentLimitTest, KeepsTheBrightnessWhenTheLimitMoves) {
  Display& display{Display::GetInstance()};
  uint8_t const brightness_before{display.GetBrightness()};
  uint8_t const index{0u};  // The E of ES IST, lit in every clock face.

  display.SetBrightness(30u);
  PixelBufferType const dimmed{ReadOutputPixels()};
  EXPECT_GT(dimmed[index].GetRed(), 0u) << "the clock face must be lit";

  display.Test();
  EXPECT_LE(ReadOutputPixels()[index].GetRed(), dimmed[index].GetRed())
      << "the display test must not be brighter than what is set";

  DrawClockFace(10u, 4u);
  display.ApplyBrightness();
  EXPECT_TRUE(ArePixelsEqual(ReadOutputPixels(), dimmed)) << "the clock face must be as dim again";

  display.Disable();
  display.Enable();
  EXPECT_TRUE(ArePixelsEqual(ReadOutputPixels(), dimmed)) << "and after off and on as well";
  display.SetBrightness(brightness_before);
}

/*!
 * Test that a brightness that changes while the display is off leaves it dark, and is the one it
 * comes back on with.
 */
TEST_F(DisplayCurrentLimitTest, StaysDarkWhenTheBrightnessChanges) {
  Display& display{Display::GetInstance()};
  uint8_t const brightness_before{display.GetBrightness()};

  display.SetBrightness(30u);
  PixelBufferType const dimmed{ReadOutputPixels()};
  display.SetBrightness(brightness_before);

  display.Disable();
  display.SetBrightness(30u);
  EXPECT_FALSE(IsAnyOutputPixelLit()) << "a new brightness must not switch the display on";

  display.Enable();
  EXPECT_TRUE(ArePixelsEqual(ReadOutputPixels(), dimmed)) << "switched on, it must have it";
  display.SetBrightness(brightness_before);
}

}  // namespace
