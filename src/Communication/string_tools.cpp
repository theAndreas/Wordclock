// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The copy of a string into a buffer and the append to one.
 */

#include "Communication/string_tools.h"

#include "utl/string_view.h"

namespace string_tools {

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
