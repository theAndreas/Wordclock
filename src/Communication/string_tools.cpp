// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The copy of a string into a buffer, and the end of a number that could not be read.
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

}  // namespace string_tools
