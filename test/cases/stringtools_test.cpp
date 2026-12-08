// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The conversions of string_tools at the ends of their ranges.

#include <gtest/gtest.h>

#include <array>
#include <limits>
#include <string_view>

#include "Communication/string_tools.h"
#include "test/check.h"

using string_tools::ResultType;

namespace {

/*
 * Converts `text` into a fresh value and reports whether the result and the value are the ones
 * expected. The value starts at `start`, so that a conversion that leaves it alone shows.
 */
template <typename T>
bool Converts(char const* text, ResultType result, T expected, T start = T{42}) {
  T value{start};
  string_tools::PositionType position{0u};
  return (string_tools::StringTo(text, position, value) == result) && (value == expected);
}

/*
 * Reads `text` into a fresh value and reports whether the result, the characters read and the value
 * are the ones expected; the value starts at 42, as above.
 */
template <typename T>
bool Reads(char const* text, ResultType result, string_tools::PositionType read, T expected) {
  T value{42};
  string_tools::PositionType position{0u};
  return (string_tools::StringTo(text, position, value) == result) && (position == read) &&
         (value == expected);
}

}  // namespace

// A size of 0 has no room for the terminator, and used to write it before the buffer.
TEST(StringToolsTest, StringCopyIntoNoRoom) {
  std::array<char, 4u> buffer{"xyz"};
  string_tools::StringCopy(&buffer[1], "abc", 0);
  EXPECT_TRUE("xyz" == std::string_view{buffer.data()}) << "a copy of size 0 writes nothing";

  string_tools::StringCopy(buffer.data(), "abcdef", buffer.size());
  EXPECT_TRUE("abc" == std::string_view{buffer.data()})
      << "a copy is cut to the buffer and terminated";
}

// An append that does not fit keeps what does and says so, which is what ends a chain of them.
TEST(StringToolsTest, StringAppendStopsAtTheEnd) {
  std::array<char, 6u> buffer{"ab"};
  EXPECT_TRUE(string_tools::StringAppend(buffer.data(), "cd", buffer.size()))
      << "an append that fits is whole";
  EXPECT_TRUE("abcd" == std::string_view{buffer.data()}) << "an append goes behind the string";
  EXPECT_TRUE(!string_tools::StringAppend(buffer.data(), "efg", buffer.size()))
      << "a cut append says so";
  EXPECT_TRUE("abcde" == std::string_view{buffer.data()})
      << "a cut append keeps what fits, terminated";
  EXPECT_TRUE(!string_tools::StringAppend(buffer.data(), "h", buffer.size()))
      << "a full buffer takes nothing";
  EXPECT_TRUE(string_tools::StringAppend(buffer.data(), "", buffer.size()))
      << "nothing is whole in a full buffer";
  EXPECT_TRUE("abcde" == std::string_view{buffer.data()}) << "a full buffer is left as it was";
  EXPECT_TRUE(!string_tools::StringAppend(&buffer[1], "x", 0))
      << "an append of size 0 says it is cut";
  EXPECT_TRUE("abcde" == std::string_view{buffer.data()}) << "an append of size 0 writes nothing";

  std::array<char, 3u> unterminated{{'a', 'b', 'c'}};
  EXPECT_TRUE(!string_tools::StringAppend(unterminated.data(), "x", unterminated.size()))
      << "a buffer without a terminator takes nothing";
  EXPECT_TRUE(unterminated[2] == 'c') << "a buffer without a terminator is left as it was";
}

/*
 * A number beyond its type is refused, with the value left as it was and the position behind its
 * digits, so that the parser goes on behind them: a digit read as the start of the next option
 * would be answered as an unknown one.
 */
TEST(StringToolsTest, SignedConversionKeepsToTheType) {
  EXPECT_TRUE(Reads<int8_t>("127", ResultType::kOk, 3u, 127)) << "127 fits an int8_t";
  EXPECT_TRUE(Reads<int8_t>("-128", ResultType::kOk, 4u, -128)) << "-128 fits an int8_t";
  EXPECT_TRUE(Reads<int8_t>("12-M1", ResultType::kOk, 2u, 12)) << "a number ends at its last digit";
  EXPECT_TRUE(Reads<int8_t>("200", ResultType::kOverflow, 3u, 42)) << "200 is beyond an int8_t";
  EXPECT_TRUE(Reads<int8_t>("-200", ResultType::kOverflow, 4u, 42))
      << "-200 is beyond it below, and read up to its last digit";
  EXPECT_TRUE(Reads<int16_t>("40000", ResultType::kOverflow, 5u, 42))
      << "40000 is beyond an int16_t";
  EXPECT_TRUE(Reads<int64_t>("99999999999999999999", ResultType::kOverflow, 20u, 42))
      << "a number beyond an int64_t is refused as well";
  EXPECT_TRUE(Reads<int8_t>("x", ResultType::kNoValue, 0u, 42)) << "no number leaves the value";
  EXPECT_TRUE(Reads<int8_t>("-M1", ResultType::kNoValue, 0u, 42))
      << "a minus without a digit is no number but the next option";
  EXPECT_TRUE(Reads<int8_t>("-", ResultType::kNoValue, 0u, 42)) << "nor is a minus at the end";
  EXPECT_TRUE(Reads<int8_t>("", ResultType::kNoValue, 0u, 42)) << "and an empty string holds none";
}

// A minus is no part of an unsigned number, and such a number is below the type, not missing.
TEST(StringToolsTest, UnsignedConversionRefusesANegativeNumber) {
  EXPECT_TRUE(Reads<uint32_t>("-1", ResultType::kOverflow, 2u, 42u)) << "-1 is below a uint32_t";
  EXPECT_TRUE(Reads<uint8_t>("-0", ResultType::kOverflow, 2u, 42u)) << "and -0 below a uint8_t";
  EXPECT_TRUE(Reads<uint8_t>("255", ResultType::kOk, 3u, 255u)) << "255 fits a uint8_t";
  EXPECT_TRUE(Reads<uint8_t>("256", ResultType::kOverflow, 3u, 42u)) << "256 is beyond a uint8_t";
  EXPECT_TRUE(Reads<uint8_t>("-M1", ResultType::kNoValue, 0u, 42u))
      << "a minus without a digit is the next option here too";
}

// A number has one spelling, as std::from_chars() reads it; what strtol() took besides is none.
TEST(StringToolsTest, IntegerConversionTakesDigitsOnly) {
  EXPECT_TRUE(Reads<uint8_t>(" 5", ResultType::kNoValue, 0u, 42u))
      << "a space before the digits is not";
  EXPECT_TRUE(Reads<uint8_t>("+7", ResultType::kNoValue, 0u, 42u)) << "nor is a plus";
  EXPECT_TRUE(Reads<int8_t>(" -5", ResultType::kNoValue, 0u, 42)) << "nor a space before a minus";
}

// The digits of a base above 10 are letters, of either case, and are skipped as digits too.
TEST(StringToolsTest, IntegerConversionInAnotherBase) {
  uint8_t value{42u};
  string_tools::PositionType position{0u};
  EXPECT_TRUE((string_tools::StringTo("fF-", position, value, 16u) == ResultType::kOk) &&
              (value == 0xFFu) && (position == 2u))
      << "ff is 255 in base 16";
  value = 42u;
  EXPECT_TRUE((string_tools::StringTo("1Ff", position, value, 16u) == ResultType::kOverflow) &&
              (value == 42u) && (position == 3u))
      << "1ff is beyond a uint8_t, and its letters are read up to the last";
  EXPECT_TRUE((string_tools::StringTo("g", position, value, 16u) == ResultType::kNoValue) &&
              (position == 0u))
      << "g is no digit of base 16";
}

// A negative number out of range used to set the smallest positive value, and a float beyond its
// range but within a double's was cast to infinity and taken.
TEST(StringToolsTest, FloatConversionKeepsToTheType) {
  EXPECT_TRUE(Converts<float>("1.5", ResultType::kOk, 1.5f)) << "1.5 fits a float";
  EXPECT_TRUE(Converts<float>("1e39", ResultType::kOverflow, std::numeric_limits<float>::max()))
      << "1e39 is beyond a float, at its top";
  EXPECT_TRUE(Converts<float>("-1e39", ResultType::kOverflow, std::numeric_limits<float>::lowest()))
      << "-1e39 is beyond a float, at its bottom";
  EXPECT_TRUE(
      Converts<double>("-1e999", ResultType::kOverflow, std::numeric_limits<double>::lowest()))
      << "-1e999 is beyond a double, at its bottom";
  EXPECT_TRUE(Converts<double>("inf", ResultType::kOverflow, std::numeric_limits<double>::max()))
      << "inf is beyond a double";
  EXPECT_TRUE(Converts<double>("1e-999", ResultType::kOverflow, 0.0))
      << "1e-999 is too close to zero, and 0";
}
