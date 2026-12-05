// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why there is no temperature to give.
 */

#ifndef WORDCLOCK_SRC_TEMPERATURE_TEMPERATUREERROR_H_
#define WORDCLOCK_SRC_TEMPERATURE_TEMPERATUREERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why there is no temperature to give. */
enum class TemperatureError : uint8_t {
  kNoReading, /*!< The chip has not answered once since the start, or none is fitted. */
};

/*!
 * \brief The name of the group, `"temperature"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kTemperatureErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of a TemperatureError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(TemperatureError) {
  return utl::ErrorGroup{kTemperatureErrorGroup};
}

#endif  // WORDCLOCK_SRC_TEMPERATURE_TEMPERATUREERROR_H_
