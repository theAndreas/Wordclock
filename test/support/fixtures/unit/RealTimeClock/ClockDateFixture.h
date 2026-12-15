// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/RealTimeClock/ClockDateTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_REALTIMECLOCK_CLOCKDATEFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_REALTIMECLOCK_CLOCKDATEFIXTURE_H_

#include <gtest/gtest.h>

#include <array>

#include "ClockDate.h"
#include "utl/utility.h"

class ClockDateTest : public testing::Test {
 protected:
  /*
   * Counts the dates from 1 January 2000 to 31 December 2099 that do not fall on their weekday,
   * by a count that knows nothing of the formula: 1 January 2000 was a Saturday, and every day
   * after it is the next weekday. Within these years every fourth year is a leap year, 2000
   * included.
   */
  static uint16_t CountDatesOffTheirWeekday() {
    uint8_t weekday{static_cast<uint8_t>(utl::to_underlying(ClockDate::WeekdayType::kSaturday))};
    uint16_t wrong{0u};

    for (uint16_t year{2000u}; year <= 2099u; year++) {
      for (uint8_t month{1u}; month <= 12u; month++) {
        wrong = static_cast<uint16_t>(wrong + CountWrongWeekdays(year, month, weekday));
      }
    }
    return wrong;
  }

 private:
  static uint8_t GetDaysOfMonth(uint16_t year, uint8_t month) {
    constexpr std::array<uint8_t, 12u> kDaysOfMonth{
        {31u, 28u, 31u, 30u, 31u, 30u, 31u, 31u, 30u, 31u, 30u, 31u}};
    bool const is_leap_february{(month == 2u) && ((year % 4u) == 0u)};
    return static_cast<uint8_t>(kDaysOfMonth[month - 1u] + (is_leap_february ? 1u : 0u));
  }

  // Counts the days of the month that do not fall on `weekday`, which steps on with every day.
  static uint16_t CountWrongWeekdays(uint16_t year, uint8_t month, uint8_t& weekday) {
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
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_REALTIMECLOCK_CLOCKDATEFIXTURE_H_
