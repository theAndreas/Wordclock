// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief How a reading is written as text.
 */

#include "Temperature.h"

#include "utl/null_character.h"

// Both public forms come through here, so the digits cannot drift apart between what
// is shown and what is reported - only the degree sign differs.
utl::Status Temperature::AppendReading(char* string, bool with_degree_sign) const {
  utl::Result<TemperatureType> const reading{GetTemperature()};

  string[0u] = utl::kNullCharacter;
  if (!reading.IsOk()) {
    return reading.status();
  }
  TemperatureType const tenths{reading.value()};

  char* position = string;
  position = AppendSign(tenths, position);
  position = AppendNumber(WholeDegrees(tenths), position);
  position = AppendChar(kDecimalPoint, position);
  position = AppendNumber(TenthOfDegree(tenths), position);
  position = AppendDegreeSign(with_degree_sign, position);
  position = AppendChar(kDegreeUnit, position);
  *position = utl::kNullCharacter;
  return utl::Status::Ok();
}
