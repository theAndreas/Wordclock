// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The copy of a string into a buffer, the append to one, the end of a number that could not
 *        be read, and the conversion of one in floating point.
 */

#include "Communication/string_tools.h"

#include <errno.h>
#include <stdlib.h>

#include "utl/limits.h"

namespace string_tools {

namespace {

// The body of both StringTo() of a floating-point type.
template <typename Float>
ResultType StringToFloat(char const* string, PositionType& position, Float& value) {
  char* end{nullptr};
  errno = 0;
  // Utl parses no floating point, and `string` is terminated, as every message is.
  double const value_big{strtod(string, &end)};  // NOLINT(bugprone-unsafe-functions)
  position = internal::ToPosition(string, end);

  if (string == end) {
    return ResultType::kNoValue;
  }
  if (value_big > static_cast<double>(utl::numeric_limits<Float>::Max())) {
    value = utl::numeric_limits<Float>::Max();
    return ResultType::kOverflow;
  }
  if (value_big < static_cast<double>(utl::numeric_limits<Float>::Lowest())) {
    value = utl::numeric_limits<Float>::Lowest();
    return ResultType::kOverflow;
  }
  if (errno == ERANGE) {
    // Within the range, so what strtod() reports is an underflow.
    value = 0;
    return ResultType::kOverflow;
  }
  value = static_cast<Float>(value_big);
  return ResultType::kOk;
}

}  // namespace

// Two overloads rather than a template: a call with a float or a double picks one of them over the
// template of the integers, which needs no trait to tell the two apart.
ResultType StringTo(char const* string, PositionType& position, float& value, uint8_t /*base*/) {
  return StringToFloat(string, position, value);
}

ResultType StringTo(char const* string, PositionType& position, double& value, uint8_t /*base*/) {
  return StringToFloat(string, position, value);
}

namespace internal {

/*
 * A walk of pointers, as from_chars() takes and gives them: the same with indexes into a view cost
 * 32 bytes of AVR flash.
 */
// NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
char const* SkipNumber(char const* string, char const* last, uint8_t base) {
  char const* digits{string};
  if ((digits != last) && (*digits == '-')) {
    digits++;
  }
  char const* end{digits};
  while ((end != last) && IsDigit(*end, base)) {
    end++;
  }
  return (end == digits) ? string : end;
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
