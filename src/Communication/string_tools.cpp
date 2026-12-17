// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The copy of a string into a buffer, the append to one, and the conversion of a number,
 *        what utl::from_chars() read and one in floating point.
 */

#include "Communication/string_tools.h"

#include "utl/charconv.h"
#include "utl/charconv_error.h"
#include "utl/string_view.h"

namespace string_tools {

ResultType StringTo(char const* string, PositionType& position, float& value, uint8_t /*base*/) {
  utl::string_view const text{string};
  return internal::ToResultType(string, utl::from_chars(text.begin(), text.end(), value), position);
}

namespace internal {

namespace {

constexpr uint8_t kDecimalDigits{10u};  // The digits 0 to 9, which the letters of a base follow.
constexpr uint8_t kNoDigit{36u};        // The value of a char that is no digit of any base.

// The value of a digit of a base up to 36, or kNoDigit for a char that is none.
uint8_t ToDigitValue(char character) {
  if ((character >= '0') && (character <= '9')) {
    return static_cast<uint8_t>(character - '0');
  }
  if ((character >= 'a') && (character <= 'z')) {
    return static_cast<uint8_t>(character - 'a' + kDecimalDigits);
  }
  if ((character >= 'A') && (character <= 'Z')) {
    return static_cast<uint8_t>(character - 'A' + kDecimalDigits);
  }
  return kNoDigit;
}

// How many digits of `base` `text` starts with.
PositionType CountDigits(utl::string_view text, uint8_t base) {
  PositionType count{0u};
  for (char const character : text) {
    if (ToDigitValue(character) >= base) {
      break;
    }
    count++;
  }
  return count;
}

}  // namespace

ResultType ToResultType(char const* string, utl::from_chars_result const& read,
                        PositionType& position) {
  position = ToPosition(string, read.ptr);
  if (read.ec.IsOk()) {
    return ResultType::kOk;
  }
  return (read.ec == utl::CharconvError::kOutOfRange) ? ResultType::kOverflow
                                                      : ResultType::kNoValue;
}

/*
 * One function for every unsigned type rather than a part of the template, and its own count of
 * the digits rather than utl::from_chars() behind the minus: a copy per type, reading the digits
 * with from_chars() of the type, cost the AVR 106 bytes of flash more, and from_chars() of one
 * type for all of them still 92.
 */
ResultType ToUnsignedResult(char const* string, ResultType result, uint8_t base,
                            PositionType& position) {
  if ((result != ResultType::kNoValue) || (*string != '-')) {
    return result;
  }
  utl::string_view digits{string};
  digits.remove_prefix(1u);
  PositionType const count{CountDigits(digits, base)};
  if (count == 0u) {
    return ResultType::kNoValue;
  }
  position = static_cast<PositionType>(count + 1u);
  return ResultType::kOverflow;
}

}  // namespace internal

void StringCopy(utl::span<char> destination, char const* source) {
  if (destination.empty()) {
    return;
  }
  size_t index{0u};
  /*
   * The source is read up to its terminator, which needs a pointer: a view of it would first have
   * to find its length, which cost 30 bytes of AVR flash across the callers.
   */
  // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  for (; (index < (destination.size() - 1u)) && (source[index] != kNullCharacter); index++) {
    destination[index] = source[index];
  }
  // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  // The rest of the buffer cleared, as strncpy() did: the settings are stored and compared as
  // bytes, and what lay behind an old, longer string would count as a change.
  for (; index < destination.size(); index++) {
    destination[index] = kNullCharacter;
  }
}

void StringCopy(utl::span<char> destination, utl::string_view text) {
  if (destination.empty()) {
    return;
  }
  size_t index{0u};
  for (; (index < (destination.size() - 1u)) && (index < text.size()); index++) {
    destination[index] = text[index];
  }
  for (; index < destination.size(); index++) {
    destination[index] = kNullCharacter;
  }
}

bool StringAppend(utl::span<char> destination, utl::string_view text) {
  // The end of the string, searched no further than the buffer goes.
  size_t index{0u};
  while ((index < destination.size()) && (destination[index] != kNullCharacter)) {
    index++;
  }
  if (index >= destination.size()) {
    return false;
  }
  // The room left, one short of the buffer's end for the terminator.
  size_t const room{destination.size() - 1u - index};
  size_t const count{(text.size() < room) ? text.size() : room};
  for (size_t taken{0u}; taken < count; taken++) {
    destination[index] = text[taken];
    index++;
  }
  destination[index] = kNullCharacter;
  return count == text.size();
}

}  // namespace string_tools
