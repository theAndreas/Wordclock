// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The comparison of two sets of clock words.

#include "ClockWords.h"

#include <gtest/gtest.h>

#include "Display/display_words.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that clock words equal themselves and compare unequal on a change in any one of the three
 * fields. The display update hangs on this comparison: a difference it misses is a word change
 * that goes unnoticed, and the display stays behind.
 *
 * - The same words: equal.
 * - Another "it is", another hour word, another minute word: each unequal.
 */
TEST(ClockWordsTest, ComparesUnequalOnAChangeInAnyField) {
  ClockWords const words{WordsAt(10u, 15u)};

  // Compared with itself on purpose: the operator is what is under test.
  EXPECT_EQ(words, words) << "clock words must equal themselves";

  ClockWords different_it_is{words};
  different_it_is.SetShowItIs(!words.GetShowItIs());
  EXPECT_NE(different_it_is, words) << "a different \"it is\" must compare unequal";

  ClockWords different_hour{words};
  ClockWords::HourWordsType hour_words{words.GetHourWords()};
  hour_words[0] = (hour_words[0] == display_words::WordIdType::kNone)
                      ? display_words::WordIdType::kEs
                      : display_words::WordIdType::kNone;
  different_hour.SetHourWords(hour_words);
  EXPECT_NE(different_hour, words) << "a different hour word must compare unequal";

  ClockWords different_minute{words};
  ClockWords::MinutesWordsType minute_words{words.GetMinuteWords()};
  minute_words[0] = (minute_words[0] == display_words::WordIdType::kNone)
                        ? display_words::WordIdType::kEs
                        : display_words::WordIdType::kNone;
  different_minute.SetMinuteWords(minute_words);
  EXPECT_NE(different_minute, words) << "a different minute word must compare unequal";
}

}  // namespace
