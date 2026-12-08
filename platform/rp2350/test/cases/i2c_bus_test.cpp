// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * How this backend opens the bus the BH1750 and the DS3231 share: the pins and the clock reach
 * Wire, and the clock does so after begin(), which would otherwise put its default back over it.
 * A clock other than that default is asked for, or the order could not be seen.
 */
#include <Wire.h>
#include <gtest/gtest.h>

#include "I2cBus.h"

namespace {
constexpr uint8_t kPinSda{4u};
constexpr uint8_t kPinScl{5u};
constexpr uint32_t kFastClockHz{400000u};

TEST(I2cBusTest, OpenSetsThePinsAndTheClock) {
  Wire = TwoWire{};
  EXPECT_TRUE(I2cBus::Open(kPinSda, kPinScl, kFastClockHz).IsOk()) << "the bus counts as open";
  EXPECT_TRUE((Wire.Sda == kPinSda) && (Wire.Scl == kPinScl)) << "on the pins asked for";
  EXPECT_EQ(Wire.Clock, kFastClockHz) << "at the clock asked for, set after begin()";
}
}  // namespace
