// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The copy of a string into a buffer, and the end of a number that could not be read.
 */

#include "Communication/string_tools.h"

#include <string.h>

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
  strncpy(destination, source, length - 1u);
  destination[length - 1u] = kNullCharacter;
}

}  // namespace string_tools
