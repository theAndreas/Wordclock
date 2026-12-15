// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The conversions of string_tools at the ends of their ranges.

#include <gtest/gtest.h>

#include <limits>
#include <string>
#include <string_view>

#include "Communication/string_tools.h"
#include "test/support/printers.h"
#include "utl/array.h"
#include "utl/span.h"

using string_tools::ResultType;

namespace {

/*
 * Reads `text` into a fresh value and reports whether the result, the characters read and the value
 * are the ones expected. The value starts at 42, so that a conversion that leaves it alone shows.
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
  utl::array<char, 4u> buffer{"xyz"};
  string_tools::StringCopy(utl::span<char>{&buffer[1], 0u}, "abc");
  EXPECT_EQ(std::string_view{buffer.data()}, "xyz") << "a copy of size 0 writes nothing";

  string_tools::StringCopy(buffer, "abcdef");
  EXPECT_EQ(std::string_view{buffer.data()}, "abc") << "a copy is cut to the buffer and terminated";
}

// An append that does not fit keeps what does and says so, which is what ends a chain of them.
TEST(StringToolsTest, StringAppendStopsAtTheEnd) {
  utl::array<char, 6u> buffer{"ab"};
  EXPECT_TRUE(string_tools::StringAppend(buffer, "cd")) << "an append that fits is whole";
  EXPECT_EQ(std::string_view{buffer.data()}, "abcd") << "an append goes behind the string";
  EXPECT_FALSE(string_tools::StringAppend(buffer, "efg")) << "a cut append says so";
  EXPECT_EQ(std::string_view{buffer.data()}, "abcde") << "a cut append keeps what fits, terminated";
  EXPECT_FALSE(string_tools::StringAppend(buffer, "h")) << "a full buffer takes nothing";
  EXPECT_TRUE(string_tools::StringAppend(buffer, "")) << "nothing is whole in a full buffer";
  EXPECT_EQ(std::string_view{buffer.data()}, "abcde") << "a full buffer is left as it was";
  EXPECT_FALSE(string_tools::StringAppend(utl::span<char>{&buffer[1], 0u}, "x"))
      << "an append of size 0 says it is cut";
  EXPECT_EQ(std::string_view{buffer.data()}, "abcde") << "an append of size 0 writes nothing";

  utl::array<char, 3u> unterminated{{'a', 'b', 'c'}};
  EXPECT_FALSE(string_tools::StringAppend(unterminated, "x"))
      << "a buffer without a terminator takes nothing";
  EXPECT_EQ(unterminated[2], 'c') << "a buffer without a terminator is left as it was";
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
  EXPECT_TRUE(Reads<uint8_t>("-", ResultType::kNoValue, 0u, 42u)) << "nor is a minus at the end";
  EXPECT_TRUE(Reads<uint8_t>("-300 ", ResultType::kOverflow, 4u, 42u))
      << "and a minus before a number beyond the type ends behind its digits too";
}

// A minus before the letters of a base above 10 ends behind them as well, of either case.
TEST(StringToolsTest, UnsignedConversionRefusesANegativeNumberOfAnyBase) {
  uint8_t value{42u};
  string_tools::PositionType position{0u};
  EXPECT_TRUE((string_tools::StringTo("-fF~", position, value, 16u) == ResultType::kOverflow) &&
              (value == 42u) && (position == 3u))
      << "-ff is below a uint8_t in base 16, and ends before the ~";
  EXPECT_TRUE((string_tools::StringTo("-1[", position, value, 16u) == ResultType::kOverflow) &&
              (position == 2u))
      << "and -1 before a char between the upper and the lower case letters";
  position = 7u;
  EXPECT_TRUE((string_tools::StringTo("-g", position, value, 16u) == ResultType::kNoValue) &&
              (position == 0u))
      << "a letter beyond the base is no digit of it";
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

/*
 * A float has one spelling too, as utl::from_chars() reads it, and a number beyond a float is
 * refused as an integer beyond its type is: the value left as it was, the position behind the
 * number, its exponent included, so that a minus in the exponent is not read as the next option.
 */
TEST(StringToolsTest, FloatConversionKeepsToTheType) {
  EXPECT_TRUE(Reads<float>("1.5", ResultType::kOk, 3u, 1.5f)) << "1.5 fits a float";
  EXPECT_TRUE(Reads<float>("2.5e-1-M", ResultType::kOk, 6u, 0.25f)) << "an exponent is read";
  EXPECT_TRUE(Reads<float>("-2.5-M", ResultType::kOk, 4u, -2.5f)) << "a minus is read";
  EXPECT_TRUE(Reads<float>("1e-M", ResultType::kOk, 1u, 1.0f))
      << "an e without digits is no exponent, and the minus begins the next option";
  EXPECT_TRUE(Reads<float>("1.5e99.2", ResultType::kOverflow, 6u, 42.0f))
      << "a second point ends the number";
  EXPECT_TRUE(Reads<float>("-.5e99", ResultType::kOverflow, 6u, 42.0f))
      << "digits behind the point alone are a number";
}

// The ends of a float: what lies on them is read, what lies beyond them is refused.
TEST(StringToolsTest, FloatConversionReachesTheEndsOfAFloat) {
  EXPECT_TRUE(
      Reads<float>("3.40282347e38", ResultType::kOk, 13u, std::numeric_limits<float>::max()))
      << "the largest float";
  EXPECT_TRUE(Reads<float>("3.4028236e38", ResultType::kOverflow, 12u, 42.0f))
      << "a number that rounds beyond it";
  EXPECT_TRUE(Reads<float>("1e39", ResultType::kOverflow, 4u, 42.0f))
      << "1e39 is beyond a float, at its top";
  EXPECT_TRUE(Reads<float>("-1e39", ResultType::kOverflow, 5u, 42.0f))
      << "-1e39 is beyond a float, at its bottom";
  EXPECT_TRUE(Reads<float>("1e-40", ResultType::kOk, 5u, 1e-40f)) << "a subnormal float is read";
  EXPECT_TRUE(Reads<float>("1e-50-M", ResultType::kOverflow, 5u, 42.0f))
      << "1e-50 is too close to zero, and skipped up to the next option";
}

// What strtod() took besides a number's one spelling is none.
TEST(StringToolsTest, FloatConversionTakesTheNumberOnly) {
  EXPECT_TRUE(Reads<float>(" 1.5", ResultType::kNoValue, 0u, 42.0f)) << "a space before it is not";
  EXPECT_TRUE(Reads<float>("+1.5", ResultType::kNoValue, 0u, 42.0f)) << "nor is a plus";
  EXPECT_TRUE(Reads<float>("inf", ResultType::kNoValue, 0u, 42.0f)) << "nor inf";
  EXPECT_TRUE(Reads<float>("nan", ResultType::kNoValue, 0u, 42.0f)) << "nor nan";
  EXPECT_TRUE(Reads<float>(".", ResultType::kNoValue, 0u, 42.0f)) << "nor a point alone";
  EXPECT_TRUE(Reads<float>("-.", ResultType::kNoValue, 0u, 42.0f)) << "nor one behind a minus";
  EXPECT_TRUE(Reads<float>("-M1", ResultType::kNoValue, 0u, 42.0f))
      << "a minus without a digit is the next option";
  EXPECT_TRUE(Reads<float>("e5", ResultType::kNoValue, 0u, 42.0f)) << "nor an exponent alone";
  EXPECT_TRUE(Reads<float>("", ResultType::kNoValue, 0u, 42.0f)) << "nor nothing";
  EXPECT_TRUE(Reads<float>("-", ResultType::kNoValue, 0u, 42.0f)) << "nor a minus at the end";
}

// The end of a number beyond a float, as the parser goes on behind it, however it is spelled.
TEST(StringToolsTest, FloatOverflowIsSkippedWhole) {
  std::string const digits(41, '9');
  EXPECT_TRUE(Reads<float>(digits.c_str(), ResultType::kOverflow, 41u, 42.0f))
      << "41 digits without an exponent";
  EXPECT_TRUE(Reads<float>((digits + "e-M").c_str(), ResultType::kOverflow, 41u, 42.0f))
      << "an e without digits behind them is not part of them";
  EXPECT_TRUE(Reads<float>((digits + "-M").c_str(), ResultType::kOverflow, 41u, 42.0f))
      << "the next option right behind them";
  EXPECT_TRUE(Reads<float>((digits + "e").c_str(), ResultType::kOverflow, 41u, 42.0f))
      << "an e at the end";
  EXPECT_TRUE(Reads<float>((digits + "e+").c_str(), ResultType::kOverflow, 41u, 42.0f))
      << "an e and a sign at the end";
  EXPECT_TRUE(Reads<float>("1E39-M", ResultType::kOverflow, 4u, 42.0f)) << "an E as an e";
  EXPECT_TRUE(Reads<float>("1e+39-M", ResultType::kOverflow, 5u, 42.0f)) << "a plus in it";
}
