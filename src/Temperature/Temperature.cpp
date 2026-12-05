// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief How a reading is written as text.
 */

#include "Temperature.h"

#include <stddef.h>

#include "utl/charconv.h"
#include "utl/index_error.h"
#include "utl/null_character.h"

/*
 * Both public forms come through here, so the digits cannot drift apart between what is shown
 * and what is reported - only the degree sign differs. The string is emptied before anything
 * can fail, so that a caller who drops the status reads nothing rather than what was there.
 */
utl::Status Temperature::AppendReading(utl::span<char> string, bool with_degree_sign) const {
  if (string.empty()) {
    return utl::IndexError::kOutOfRange;
  }
  string[0u] = utl::kNullCharacter;
  size_t const needed{with_degree_sign ? kStringToShowLength : kStringLength};
  if (string.size() < needed) {
    return utl::IndexError::kOutOfRange;
  }

  utl::Result<TemperatureType> const reading{GetTemperature()};
  if (!reading.IsOk()) {
    return reading.status();
  }
  TemperatureType const tenths{reading.value()};

  char* position{string.data()};
  char const* const end{string.end()};
  position = AppendSign(tenths, position);
  position = AppendNumber(WholeDegrees(tenths), position, end);
  position = AppendChar(kDecimalPoint, position);
  position = AppendNumber(TenthOfDegree(tenths), position, end);
  position = AppendDegreeSign(with_degree_sign, position);
  position = AppendChar(kDegreeUnit, position);
  *position = utl::kNullCharacter;
  return utl::Status::Ok();
}

// The room was checked once, before anything was written, so to_chars() has it and its error
// cannot come; the fallback only leaves the position where it was.
char* Temperature::AppendNumber(uint16_t value, char* position, char const* end) {
  return utl::to_chars(position, end, value).ValueOr(position);
}
