// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Display/DisplayBrightnessTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_DISPLAY_DISPLAYBRIGHTNESSFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_DISPLAY_DISPLAYBRIGHTNESSFIXTURE_H_

#include <gtest/gtest.h>

#include "DisplayBrightness.h"
#include "Illuminance.h"

/*
 * The automatic of DisplayBrightness against the light sensor's reading. The sensor is the
 * simulator's stub, so a room is a number set from here; the sensor is a singleton, so each test
 * starts and ends with its defaults, for a run of every test in one process.
 */
class DisplayBrightnessTest : public testing::Test {
 protected:
  /*
   * The automatic's floor, which DisplayBrightness keeps to itself. Repeated here on purpose: a
   * test that read the constant from the class under test could not tell that the value moved.
   */
  static constexpr uint8_t kAutomaticFloor{8u};

  void SetUp() override { RestoreDefaults(); }
  void TearDown() override { RestoreDefaults(); }

  // The lower bound before the upper, as a range is written; a test that swaps them does so on
  // purpose.
  // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
  static void SetBounds(Illuminance::IlluminanceType dark, Illuminance::IlluminanceType bright) {
    Illuminance::GetInstance().SetCalibrationValuesMinValue(dark);
    Illuminance::GetInstance().SetCalibrationValuesMaxValue(bright);
  }

  // A fresh DisplayBrightness each time, so nothing carries over between the rooms of a test.
  static uint8_t AutomaticAt(Illuminance::IlluminanceType lux, uint8_t setting) {
    DisplayBrightness brightness;

    SetRoom(lux);
    brightness.SetBrightness(setting);
    brightness.EnableAutomatic();

    return brightness.CalcConfiguredBrightness();
  }

 private:
  // The reading the automatic works from. Task() is what carries the stub's static into the
  // driver, which is the same path the scheduler takes on hardware.
  static void SetRoom(Illuminance::IlluminanceType lux) {
    BH1750::SetSimulatedIlluminance(lux);
    Illuminance::GetInstance().Task();
  }

  static void RestoreDefaults() {
    Illuminance::GetInstance().ResetToDefaults();
    BH1750::SetSimulatedIlluminance(BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE);
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_DISPLAY_DISPLAYBRIGHTNESSFIXTURE_H_
