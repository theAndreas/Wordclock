// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The uptime's carries from seconds to minutes, hours and days.

#include "Uptime.h"

#include <gtest/gtest.h>

#include "test/support/printers.h"

namespace {

/*!
 * Test that the uptime carries its seconds into minutes, hours and days, and that a day's worth of
 * ticks lands exactly on one day, not near it. It is driven through its own task rather than
 * through the clock: the thing worth proving is the carry, and a test that waited for it would
 * take a day. Counting is what replaced dividing a millisecond counter down, which ran out after
 * 45 days on a field a wall clock outlives.
 * From the turn of a day rather than from the start: a case before may have counted any number of
 * seconds, and the uptime does not tell its seconds. The days are counted from there, as the day
 * it turns to is whatever that case left.
 *
 * - Ticked to the turn of a day.
 * - 59 seconds: no minute yet; the sixtieth: one.
 * - On to the hour: one hour, no minutes.
 * - On to the end of the day: the next day exactly, no hours, no minutes.
 * - A second day, because one carry does not show that the next one comes the same way.
 */
TEST(UptimeTest, CountsEachCarryWithoutWrapping) {
  Uptime& uptime{Uptime::GetInstance()};
  uint16_t const day_before{uptime.GetDays()};
  for (unsigned int second{0u}; (second < (24u * 60u * 60u)) && (uptime.GetDays() == day_before);
       second++) {
    uptime.Task();
  }
  ASSERT_NE(uptime.GetDays(), day_before) << "a day of seconds must reach the turn of a day";
  uint16_t const first_day{uptime.GetDays()};

  for (unsigned int second{0u}; second < 59u; second++) {
    uptime.Task();
  }
  EXPECT_EQ(uptime.GetMinutes(), 0u) << "the minute must not turn before the sixtieth second";
  uptime.Task();
  EXPECT_EQ(uptime.GetMinutes(), 1u) << "and must turn on it";

  /* On to the hour, from the one minute already counted. */
  for (unsigned int second{0u}; second < (59u * 60u); second++) {
    uptime.Task();
  }
  EXPECT_TRUE((uptime.GetHours() == 1u) && (uptime.GetMinutes() == 0u))
      << "sixty minutes must be one hour and no minutes";

  for (unsigned int second{0u}; second < (23u * 60u * 60u); second++) {
    uptime.Task();
  }
  EXPECT_TRUE((uptime.GetDays() == (first_day + 1u)) && (uptime.GetHours() == 0u) &&
              (uptime.GetMinutes() == 0u))
      << "twenty-four hours must be one day exactly";

  // A second day, because one carry does not show that the next one comes the same way.
  for (unsigned int second{0u}; second < (24u * 60u * 60u); second++) {
    uptime.Task();
  }
  EXPECT_TRUE((uptime.GetDays() == (first_day + 2u)) && (uptime.GetHours() == 0u) &&
              (uptime.GetMinutes() == 0u))
      << "and the day after it must follow the same way";
}

}  // namespace
