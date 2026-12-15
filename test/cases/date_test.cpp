// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The weekday of every date the clock can hold, and what a time or a date refuses to hold.

#include <gtest/gtest.h>

#include <array>

#include "ClockDate.h"
#include "ClockTime.h"
#include "RealTimeClockError.h"
#include "test/support/printers.h"
#include "utl/utility.h"

namespace {

uint8_t GetDaysOfMonth(uint16_t year, uint8_t month) {
  constexpr std::array<uint8_t, 12u> kDaysOfMonth{
      {31u, 28u, 31u, 30u, 31u, 30u, 31u, 31u, 30u, 31u, 30u, 31u}};
  bool const is_leap_february{(month == 2u) && ((year % 4u) == 0u)};
  return static_cast<uint8_t>(kDaysOfMonth[month - 1u] + (is_leap_february ? 1u : 0u));
}

// Counts the days of the month that do not fall on `weekday`, which steps on with every day.
uint16_t CountWrongWeekdays(uint16_t year, uint8_t month, uint8_t& weekday) {
  uint16_t wrong{0u};

  for (uint8_t day{1u}; day <= GetDaysOfMonth(year, month); day++) {
    ClockDate const date{year, month, day};
    if (utl::to_underlying(date.GetWeekday()) != weekday) {
      wrong++;
    }
    weekday = static_cast<uint8_t>((weekday + 1u) % 7u);
  }
  return wrong;
}

}  // namespace

/*
 * Every date from 1 January 2000 to 31 December 2099, against a count that knows nothing of the
 * formula: 1 January 2000 was a Saturday, and every day after it is the next weekday. Within
 * these years every fourth year is a leap year, 2000 included.
 *
 * All of them rather than a few, because the formula used to add the year to the day in a byte:
 * the sum wrapped, and two dates out of three came out wrong - but not 14 August 2026, the one
 * date the DS3231 test writes, which is how it went unnoticed.
 */
TEST(DateTest, WeekdayOfEveryDate) {
  uint8_t weekday{static_cast<uint8_t>(utl::to_underlying(ClockDate::WeekdayType::kSaturday))};
  uint16_t wrong{0u};

  for (uint16_t year{2000u}; year <= 2099u; year++) {
    for (uint8_t month{1u}; month <= 12u; month++) {
      wrong = static_cast<uint16_t>(wrong + CountWrongWeekdays(year, month, weekday));
    }
  }
  EXPECT_EQ(wrong, 0u) << "every date from 2000 to 2099 falls on its weekday";
}

/*
 * One past the range of each field, refused under the code that tells a time from a date: the
 * time command and the DS3231 driver report either, and a caller acting on the answer has only
 * the code to go by.
 */
TEST(DateTest, TimeAndDateRefuseWhatTheyCannotHold) {
  ClockTime time{9u, 41u, 7u};
  EXPECT_TRUE((time.SetHour(24u) == RealTimeClockError::kInvalidTime) && (time.GetHour() == 9u))
      << "an hour of 24 is no time, and the hour is kept";
  EXPECT_TRUE((time.SetMinute(60u) == RealTimeClockError::kInvalidTime) &&
              (time.GetMinute() == 41u))
      << "nor is a minute of 60";
  EXPECT_TRUE((time.SetSecond(60u) == RealTimeClockError::kInvalidTime) && (time.GetSecond() == 7u))
      << "nor a second of 60";

  ClockDate date{2026u, 8u, 14u};
  EXPECT_TRUE((date.SetYear(2100u) == RealTimeClockError::kInvalidDate) &&
              (date.GetYear() == 2026u))
      << "a year past 2099 is no date, and the year is kept";
  EXPECT_TRUE((date.SetMonth(13u) == RealTimeClockError::kInvalidDate) && (date.GetMonth() == 8u))
      << "nor is a month of 13";
  EXPECT_TRUE((date.SetDay(32u) == RealTimeClockError::kInvalidDate) && (date.GetDay() == 14u))
      << "nor a day of 32";
}
