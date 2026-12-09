// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why there is no temperature to give.
 */

#ifndef WORDCLOCK_SRC_TEMPERATURE_TEMPERATUREERROR_H_
#define WORDCLOCK_SRC_TEMPERATURE_TEMPERATUREERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why there is no temperature to give. */
enum class TemperatureError : uint8_t {
  kNoReading, /*!< The chip has not answered once since the start, or none is fitted. */
  kCount,     /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"temperature"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kTemperatureErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a TemperatureError, one per code, in flash. */
extern utl::ErrorTable<TemperatureError> const kTemperatureErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a TemperatureError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<TemperatureError> const& GetErrorTable(TemperatureError) {
  return kTemperatureErrors;
}

#endif  // WORDCLOCK_SRC_TEMPERATURE_TEMPERATUREERROR_H_
