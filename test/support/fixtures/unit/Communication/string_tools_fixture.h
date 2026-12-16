// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Communication/string_tools_test.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COMMUNICATION_STRING_TOOLS_FIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COMMUNICATION_STRING_TOOLS_FIXTURE_H_

#include <gtest/gtest.h>

#include "Communication/string_tools.h"

class StringToolsTest : public testing::Test {
 protected:
  using ResultType = string_tools::ResultType;

  /*
   * Reads `text` into a fresh value and reports whether the result, the characters read and the
   * value are the ones expected. The value starts at 42, so that a conversion that leaves it alone
   * shows.
   */
  template <typename T>
  static bool Reads(char const* text, string_tools::ResultType result,
                    string_tools::PositionType read, T expected) {
    T value{42};
    string_tools::PositionType position{0u};
    return (string_tools::StringTo(text, position, value) == result) && (position == read) &&
           (value == expected);
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COMMUNICATION_STRING_TOOLS_FIXTURE_H_
