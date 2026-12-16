// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The weekday of every date the clock can hold, and what a date refuses to hold.

#include "ClockDate.h"

#include <gtest/gtest.h>

#include "RealTimeClockError.h"
#include "test/support/fixtures/unit/RealTimeClock/ClockDateFixture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that every date of the years the clock holds, from 2000 to 2099, falls on its weekday.
 * Every date rather than a few, because the formula used to add the year to the day in a byte:
 * the sum wrapped, and two dates out of three came out wrong - but not 14 August 2026, the one
 * date the DS3231 test writes, which is how it went unnoticed.
 */
TEST_F(ClockDateTest, GivesEveryDateItsWeekday) {
  EXPECT_EQ(CountDatesOffTheirWeekday(), 0u) << "every date from 2000 to 2099 falls on its weekday";
}

/*!
 * Test that one past the range of each field is refused under the code that tells a date from a
 * time, and the field kept: the time command and the DS3231 driver report either, and a caller
 * acting on the answer has only the code to go by.
 *
 * - A year of 2100, a month of 13, a day of 32: each `kInvalidDate`, and 14 August 2026 kept.
 */
TEST_F(ClockDateTest, RefusesAFieldPastItsRangeAndKeepsIt) {
  ClockDate date{2026u, 8u, 14u};

  EXPECT_TRUE((date.SetYear(2100u) == RealTimeClockError::kInvalidDate) &&
              (date.GetYear() == 2026u))
      << "a year past 2099 is no date, and the year is kept";
  EXPECT_TRUE((date.SetMonth(13u) == RealTimeClockError::kInvalidDate) && (date.GetMonth() == 8u))
      << "nor is a month of 13";
  EXPECT_TRUE((date.SetDay(32u) == RealTimeClockError::kInvalidDate) && (date.GetDay() == 14u))
      << "nor a day of 32";
}

}  // namespace
