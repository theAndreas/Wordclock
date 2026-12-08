// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * The light sensor's driver, and what it refuses: a mode that is none, a measurement time the
 * register does not hold, a calibration before the sensor is set up, and a sensor that does not
 * answer its address. Each of them is a refusal either way, so the code is the one thing that
 * tells them apart - and the one thing these cases look at besides the state left behind.
 */
#include "BH1750.h"

#include <Wire.h>
#include <gtest/gtest.h>

#include "I2cError.h"
#include "IlluminanceError.h"

namespace {
/* What Wire's endTransmission() answers when no device acknowledged the address. */
constexpr uint8_t kAddressNotAcknowledged{2u};

/*
 * A calibration taken before the sensor is set up would be a bound it never measured, and a
 * stored zero maximum switches the automatic off for good.
 */
TEST(Bh1750Test, ASensorNotSetUpIsNotCalibrated) {
  Wire = TwoWire{};
  BH1750 sensor;

  EXPECT_TRUE(sensor.StartCalibrationMaxValue() == IlluminanceError::kNotReady &&
              sensor.StartCalibrationMinValue() == IlluminanceError::kNotReady)
      << "a sensor that is not set up is not calibrated";
  EXPECT_TRUE(sensor.GetCalibrationValuesMaxValue() == BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE &&
              sensor.GetCalibrationValuesMinValue() == BH1750_CALIBRATION_MIN_DEFAULT_LX_VALUE)
      << "and keeps the bounds it had";
}

TEST(Bh1750Test, ASilentSensorIsNotSetUp) {
  Wire = TwoWire{};
  Wire.TransmissionAnswer = kAddressNotAcknowledged;
  BH1750 sensor;

  EXPECT_TRUE(sensor.Init(BH1750::ModeType::kContinuousHighResMode) == I2cError::kNoAcknowledge &&
              sensor.GetMode() == BH1750::ModeType::kNone)
      << "a sensor that does not answer its address is not set up";
  Wire.TransmissionAnswer = 0u;
}

TEST(Bh1750Test, WhatTheSensorRefuses) {
  Wire = TwoWire{};
  BH1750 sensor;

  EXPECT_TRUE(sensor.Init(BH1750::ModeType::kNone) == IlluminanceError::kInvalidMode &&
              sensor.GetMode() == BH1750::ModeType::kNone)
      << "a sensor is not set up in no mode";
  EXPECT_TRUE(sensor.Init(BH1750::ModeType::kContinuousHighResMode).IsOk())
      << "but in a mode it is";
  EXPECT_TRUE(sensor.SetMode(BH1750::ModeType::kNone) == IlluminanceError::kInvalidMode &&
              sensor.GetMode() == BH1750::ModeType::kContinuousHighResMode)
      << "nor switched to it once it is set up";

  EXPECT_TRUE(sensor.ChangeMeasurementTime(BH1750::kRegMtMinValue - 1u) ==
                  IlluminanceError::kInvalidMeasurementTime &&
              sensor.ChangeMeasurementTime(BH1750::kRegMtMaxValue + 1u) ==
                  IlluminanceError::kInvalidMeasurementTime)
      << "a measurement time outside the register's range is refused";

  Wire.TransmissionAnswer = kAddressNotAcknowledged;
  EXPECT_TRUE(sensor.SetMode(BH1750::ModeType::kOneTimeHighResMode) == I2cError::kNoAcknowledge &&
              sensor.GetMode() == BH1750::ModeType::kContinuousHighResMode)
      << "a mode the sensor does not acknowledge is not taken";
  Wire.TransmissionAnswer = 0u;

  // 121 counts at 1.2 counts per lux: 100 lux and a fraction, clear of a rounding edge.
  Wire.respondWith({0x00u, 0x79u});
  EXPECT_TRUE(sensor.StartCalibrationMaxValue().IsOk() &&
              sensor.GetCalibrationValuesMaxValue() == 100u)
      << "and a sensor that is set up is calibrated with what it reads";
}
}  // namespace
