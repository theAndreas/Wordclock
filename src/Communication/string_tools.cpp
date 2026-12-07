// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The copy of a string into a buffer, the append to one, and the end of a number that could
 *        not be read.
 */

#include "Communication/string_tools.h"

namespace string_tools {

namespace internal {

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

}  // namespace internal

void StringCopy(char* destination, char const* source, size_t length) {
  if (length == 0u) {
    return;
  }
  size_t index{0u};
  for (; (index < (length - 1u)) && (source[index] != kNullCharacter); index++) {
    destination[index] = source[index];
  }
  // The rest of the buffer cleared, as strncpy() did: the settings are stored and compared as
  // bytes, and what lay behind an old, longer string would count as a change.
  for (; index < length; index++) {
    destination[index] = kNullCharacter;
  }
}

bool StringAppend(char* destination, utl::string_view text, size_t length) {
  // The end of the string, searched no further than the buffer goes.
  size_t index{0u};
  while ((index < length) && (destination[index] != kNullCharacter)) {
    index++;
  }
  if (index >= length) {
    return false;
  }
  // The room left, one short of the buffer's end for the terminator.
  size_t const room{length - 1u - index};
  size_t const count{(text.size() < room) ? text.size() : room};
  for (size_t taken{0u}; taken < count; taken++) {
    destination[index] = text[taken];
    index++;
  }
  destination[index] = kNullCharacter;
  return count == text.size();
}

}  // namespace string_tools
