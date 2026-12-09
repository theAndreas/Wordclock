// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The copy of a string into a buffer, the append to one, the end of a number that could not
 *        be read, and the conversion of one in floating point.
 */

#include "Communication/string_tools.h"

#include "utl/charconv.h"
#include "utl/result.h"
#include "utl/string_view.h"

namespace string_tools {

ResultType StringTo(char const* string, PositionType& position, float& value, uint8_t /*base*/) {
  utl::string_view const text{string};
  utl::Result<char const*> const end{utl::from_chars(text.begin(), text.end(), value)};
  if (end.IsOk()) {
    position = internal::ToPosition(string, end.value());
    return ResultType::kOk;
  }
  // As for an integer: from_chars() gives no end with an error, and the parser needs it.
  char const* const number_end{internal::SkipFloat(text.begin(), text.end())};
  position = internal::ToPosition(string, number_end);
  return (number_end == string) ? ResultType::kNoValue : ResultType::kOverflow;
}

namespace internal {

/*
 * A walk of pointers, as from_chars() takes and gives them: the same with indexes into a view cost
 * 32 bytes of AVR flash.
 */
// NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
namespace {

// Behind a minus at `string`; `string` where there is none.
char const* SkipMinus(char const* string, char const* last) {
  return ((string != last) && (*string == '-')) ? (string + 1) : string;
}

char const* SkipDigits(char const* string, char const* last, uint8_t base) {
  char const* end{string};
  while ((end != last) && IsDigit(*end, base)) {
    end++;
  }
  return end;
}

// Behind an exponent at `string`, an `e` or `E`, a sign and digits; `string` where there is none.
char const* SkipExponent(char const* string, char const* last) {
  if ((string == last) || ((*string != 'e') && (*string != 'E'))) {
    return string;
  }
  char const* digits{string + 1};
  if ((digits != last) && ((*digits == '+') || (*digits == '-'))) {
    digits++;
  }
  char const* const end{SkipDigits(digits, last, kDecimalDigits)};
  return (end == digits) ? string : end;
}

}  // namespace

char const* SkipNumber(char const* string, char const* last, uint8_t base) {
  char const* const digits{SkipMinus(string, last)};
  char const* const end{SkipDigits(digits, last, base)};
  return (end == digits) ? string : end;
}

char const* SkipFloat(char const* string, char const* last) {
  char const* const whole{SkipMinus(string, last)};
  char const* end{SkipDigits(whole, last, kDecimalDigits)};
  bool any_digit{end != whole};
  if ((end != last) && (*end == '.')) {
    char const* const fraction{end + 1};
    end = SkipDigits(fraction, last, kDecimalDigits);
    any_digit = any_digit || (end != fraction);
  }
  return any_digit ? SkipExponent(end, last) : string;
}
// NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)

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
