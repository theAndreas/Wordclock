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

#include "I2cError.h"
#include "IlluminanceError.h"
#include "platform/test/check.h"

namespace {
/* What Wire's endTransmission() answers when no device acknowledged the address. */
constexpr uint8_t kAddressNotAcknowledged{2u};

/*
 * A calibration taken before the sensor is set up would be a bound it never measured, and a
 * stored zero maximum switches the automatic off for good.
 */
void TestASensorNotSetUpIsNotCalibrated() {
  Wire = TwoWire{};
  BH1750 sensor;

  Check(sensor.StartCalibrationMaxValue() == IlluminanceError::kNotReady &&
            sensor.StartCalibrationMinValue() == IlluminanceError::kNotReady,
        "a sensor that is not set up is not calibrated");
  Check(sensor.GetCalibrationValuesMaxValue() == BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE &&
            sensor.GetCalibrationValuesMinValue() == BH1750_CALIBRATION_MIN_DEFAULT_LX_VALUE,
        "and keeps the bounds it had");
}

void TestASilentSensorIsNotSetUp() {
  Wire = TwoWire{};
  Wire.TransmissionAnswer = kAddressNotAcknowledged;
  BH1750 sensor;

  Check(sensor.Init(BH1750::ModeType::kContinuousHighResMode) == I2cError::kNoAcknowledge &&
            sensor.GetMode() == BH1750::ModeType::kNone,
        "a sensor that does not answer its address is not set up");
  Wire.TransmissionAnswer = 0u;
}

void TestWhatTheSensorRefuses() {
  Wire = TwoWire{};
  BH1750 sensor;

  Check(sensor.Init(BH1750::ModeType::kNone) == IlluminanceError::kInvalidMode &&
            sensor.GetMode() == BH1750::ModeType::kNone,
        "a sensor is not set up in no mode");
  Check(sensor.Init(BH1750::ModeType::kContinuousHighResMode).IsOk(), "but in a mode it is");
  Check(sensor.SetMode(BH1750::ModeType::kNone) == IlluminanceError::kInvalidMode &&
            sensor.GetMode() == BH1750::ModeType::kContinuousHighResMode,
        "nor switched to it once it is set up");

  Check(sensor.ChangeMeasurementTime(BH1750_REG_MT_MIN_VALUE - 1u) ==
                IlluminanceError::kInvalidMeasurementTime &&
            sensor.ChangeMeasurementTime(BH1750_REG_MT_MAX_VALUE + 1u) ==
                IlluminanceError::kInvalidMeasurementTime,
        "a measurement time outside the register's range is refused");

  Wire.TransmissionAnswer = kAddressNotAcknowledged;
  Check(sensor.SetMode(BH1750::ModeType::kOneTimeHighResMode) == I2cError::kNoAcknowledge &&
            sensor.GetMode() == BH1750::ModeType::kContinuousHighResMode,
        "a mode the sensor does not acknowledge is not taken");
  Wire.TransmissionAnswer = 0u;

  // 121 counts at 1.2 counts per lux: 100 lux and a fraction, clear of a rounding edge.
  Wire.respondWith({0x00u, 0x79u});
  Check(sensor.StartCalibrationMaxValue().IsOk() && sensor.GetCalibrationValuesMaxValue() == 100u,
        "and a sensor that is set up is calibrated with what it reads");
}
}  // namespace

int main() {
  TestASensorNotSetUpIsNotCalibrated();
  TestASilentSensorIsNotSetUp();
  TestWhatTheSensorRefuses();
  return Report();
}
