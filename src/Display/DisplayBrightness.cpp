// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief How the brightness setting becomes the level the LEDs are driven with.
 */

#include "DisplayBrightness.h"

#include "GammaCorrection/gamma_correction.h"

uint8_t DisplayBrightness::CalcBrightnessCorrected() const {
  return gamma_correction::Correct(brightness_);
}

uint8_t DisplayBrightness::CalcBrightnessAutomaticCorrected() const {
  return CalcBrightnessAutomatic(gamma_correction::Correct(brightness_));
}

/*
 * The room's brightness, spread between the two calibrated bounds rather than divided
 * by the upper one alone. Dividing left the lower bound with no effect at all - the
 * procedure that calibrates it answered, Persistence stored it, and nothing ever read
 * it - and it put a living room at 100 lx a sixth of a percent up a scale that ends at
 * the sensor's 65535, so the automatic held every indoor clock at its floor.
 */
uint8_t DisplayBrightness::CalcBrightnessAutomatic(uint8_t brightness) {
  Illuminance const& sensor{Illuminance::GetInstance()};

  if (brightness < kBrightnessAutomaticMinValue) {
    return brightness;
  }

  return ToAutomaticLevel(brightness, ToIlluminanceFactor(sensor.GetIlluminance(),
                                                          sensor.GetCalibrationValuesMinValue(),
                                                          sensor.GetCalibrationValuesMaxValue()));
}

uint8_t DisplayBrightness::CalcConfiguredBrightness() const {
  if (use_gamma_correction_) {
    return use_automatic_ ? CalcBrightnessAutomaticCorrected() : CalcBrightnessCorrected();
  }
  return use_automatic_ ? CalcBrightnessAutomatic() : brightness_;
}

void DisplayBrightness::ResetToDefaults() {
  brightness_ = kBrightnessInitValue;
  use_automatic_ = kUseAutomaticInitValue;
  use_gamma_correction_ = kUseGammaCorrectionInitValue;
  night_level_ = kFadeLevelFull;
}

uint8_t DisplayBrightness::CalcBrightness() const {
  uint8_t value{CalcConfiguredBrightness()};

  if (night_level_ != kFadeLevelFull) {
    value = ScaleByLevel(value, night_level_);
  }
  if (fade_level_ != kFadeLevelFull) {
    value = ScaleByLevel(value, fade_level_);
  }

  return value;
}
