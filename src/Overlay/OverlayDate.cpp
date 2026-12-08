// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief How the date overlay writes the date.
 */

#include "OverlayDate.h"

#include "utl/charconv.h"
#include "utl/null_character.h"
#include "utl/span.h"

namespace {

constexpr char kDot{'.'};

/*
 * A day, a month and a year of 2000 to 2099 fill the buffer to its terminator and no further,
 * so to_chars() has the room and its error cannot come; the fallback only leaves the position
 * where it was, and the terminator after it still lies in the buffer.
 */
template <typename Number>
char* AppendNumber(Number value, char* position, char const* end) {
  return utl::to_chars(position, end, value).ValueOr(position);
}

/*
 * A pointer that walks the buffer, as to_chars() takes and gives one: positions into a span cost
 * 156 bytes of AVR flash.
 */
// NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
char* AppendDot(char* position) {
  position[0u] = kDot;
  return &position[1u];
}
// NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)

}  // namespace

void OverlayDate::SetDateString(ClockDate current_date) {
  utl::span<char> const buffer{date_string_};
  // Short of the last char, which is the terminator's.
  char const* const end{&buffer[buffer.size() - 1u]};
  char* position{buffer.data()};
  position = AppendDot(AppendNumber(current_date.GetDay(), position, end));
  position = AppendDot(AppendNumber(current_date.GetMonth(), position, end));
  position = AppendNumber(current_date.GetYear(), position, end);
  *position = utl::kNullCharacter;
}
