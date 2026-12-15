// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/ColorCycle/ColorCycleTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COLORCYCLE_COLORCYCLEFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COLORCYCLE_COLORCYCLEFIXTURE_H_

#include <gtest/gtest.h>

#include "Clock.h"
#include "ColorCycle.h"
#include "Display.h"
#include "Pixels.h"

/*
 * Every test starts from a white clock face with the cycle off, and ends there, for a run of every
 * test in one process.
 */
class ColorCycleTest : public testing::Test {
 protected:
  void SetUp() override { StartFromWhiteClockFace(); }

  void TearDown() override { StartFromWhiteClockFace(); }

  /*
   * The colour the strip is actually carrying, read off the first lit pixel. The buffer holds
   * the colour already dimmed by the brightness, so the tests set a brightness that
   * leaves the channels recognisable rather than comparing against exact values.
   */
  static Pixel FirstLitPixel() {
    for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
      Pixel const candidate{Pixels::GetInstance().GetPixel(index)};

      if ((candidate.GetRed() != 0u) || (candidate.GetGreen() != 0u) ||
          (candidate.GetBlue() != 0u)) {
        return candidate;
      }
    }
    return Pixel(0u, 0u, 0u);
  }

  // One channel at full is the outside edge of the wheel, one channel dark is what keeps it from
  // being a paler white - together they are "saturated".
  static bool HasChannelAtFull(Pixel pixel) {
    return (pixel.GetRed() == 255u) || (pixel.GetGreen() == 255u) || (pixel.GetBlue() == 255u);
  }
  static bool HasChannelDark(Pixel pixel) {
    return (pixel.GetRed() == 0u) || (pixel.GetGreen() == 0u) || (pixel.GetBlue() == 0u);
  }

  // Whether `channel` is the strongest of the three.
  static bool Leads(uint8_t channel, uint8_t other, uint8_t another) {
    return (channel > other) && (channel > another);
  }

  static bool ArePixelsSame(Pixel left, Pixel right) {
    return (left.GetRed() == right.GetRed()) && (left.GetGreen() == right.GetGreen()) &&
           (left.GetBlue() == right.GetBlue());
  }

  static uint8_t GetMaster() { return Pixels::GetInstance().GetBrightness(); }

  /*
   * A lit clock face at full brightness, the cycle off, and a colour that is nobody's hue on
   * the wheel - so a pixel carrying the wheel's colour cannot be mistaken for one carrying the
   * setting.
   */
  static void StartFromWhiteClockFace() {
    Display& display{Display::GetInstance()};

    ColorCycle::GetInstance().SetIsActive(false);
    display.Enable();
    display.SetBrightness(255u);
    display.SetColor(255u, 255u, 255u);
    EXPECT_TRUE(Clock::GetInstance().SetTime(10u, 5u).IsOk()) << "test clock time must be accepted";
    EXPECT_TRUE(display.Show().IsOk()) << "the clock face must reach the strip";
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COLORCYCLE_COLORCYCLEFIXTURE_H_
