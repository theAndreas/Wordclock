// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * How this backend opens the bus the BH1750 and the DS3231 share: one Wire.begin() with the pins
 * and the clock, whose answer is the answer - a refused bus is not open, so the drivers try again.
 */
#include <Wire.h>
#include <gtest/gtest.h>

#include "I2cBus.h"
#include "I2cError.h"

namespace {
constexpr uint8_t kPinSda{8u};
constexpr uint8_t kPinScl{9u};
constexpr uint32_t kFastClockHz{400000u};

TEST(I2cBusTest, OpenHandsOverThePinsAndTheClock) {
  Wire = TwoWire{};
  EXPECT_TRUE(I2cBus::Open(kPinSda, kPinScl, kFastClockHz).IsOk()) << "the bus opens";
  EXPECT_TRUE((Wire.Sda == kPinSda) && (Wire.Scl == kPinScl) && (Wire.Clock == kFastClockHz))
      << "with the pins and the clock asked for";
}

TEST(I2cBusTest, ARefusedBusIsNotOpen) {
  Wire = TwoWire{};
  Wire.BeginAnswer = false;
  EXPECT_EQ(I2cBus::Open(kPinSda, kPinScl, kFastClockHz), I2cError::kNotOpen)
      << "a bus Wire.begin() refused is not open";
}
}  // namespace
