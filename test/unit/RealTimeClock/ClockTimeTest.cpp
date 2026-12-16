// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What a time refuses to hold.

#include "ClockTime.h"

#include <gtest/gtest.h>

#include "RealTimeClockError.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that one past the range of each field is refused under the code that tells a time from a
 * date, and the field kept: the time command and the DS3231 driver report either, and a caller
 * acting on the answer has only the code to go by.
 *
 * - An hour of 24, a minute of 60, a second of 60: each `kInvalidTime`, and 9:41:07 kept.
 */
TEST(ClockTimeTest, RefusesAFieldPastItsRangeAndKeepsIt) {
  ClockTime time{9u, 41u, 7u};

  EXPECT_TRUE((time.SetHour(24u) == RealTimeClockError::kInvalidTime) && (time.GetHour() == 9u))
      << "an hour of 24 is no time, and the hour is kept";
  EXPECT_TRUE((time.SetMinute(60u) == RealTimeClockError::kInvalidTime) &&
              (time.GetMinute() == 41u))
      << "nor is a minute of 60";
  EXPECT_TRUE((time.SetSecond(60u) == RealTimeClockError::kInvalidTime) && (time.GetSecond() == 7u))
      << "nor a second of 60";
}

}  // namespace
