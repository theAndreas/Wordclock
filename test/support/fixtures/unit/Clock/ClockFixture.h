// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Clock/ClockTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_CLOCK_CLOCKFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_CLOCK_CLOCKFIXTURE_H_

#include <gtest/gtest.h>

#include <algorithm>

#include "Clock.h"
#include "ClockWords.h"
#include "Display/display_words.h"

// Every test ends on the Wessi wording, the default, for a run of every test in one process.
class ClockTest : public testing::Test {
 protected:
  void TearDown() override { Clock::GetInstance().SetMode(Clock::ModeType::kWessi); }

  // Whether a word is part of what the clock would light for a time, which is what the
  // regional wordings differ in.
  static bool WordsContain(ClockWords const& words, display_words::WordIdType word) {
    ClockWords::WordsListType const list{words.GetWordsList()};
    return std::any_of(list.begin(), list.end(),
                       [word](display_words::WordIdType id) { return id == word; });
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_CLOCK_CLOCKFIXTURE_H_
