// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the light sensor did not take a setting or a calibration.
 */

#ifndef WORDCLOCK_SRC_ILLUMINANCE_ILLUMINANCEERROR_H_
#define WORDCLOCK_SRC_ILLUMINANCE_ILLUMINANCEERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the light sensor did not take a setting or a calibration. */
enum class IlluminanceError : uint8_t {
  kNotReady,               /*!< The sensor is not set up yet, or none is fitted. */
  kInvalidMode,            /*!< The mode is ModeType::kNone. */
  kInvalidMeasurementTime, /*!< The measurement time lies outside the range the sensor takes. */
  kCount,                  /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"illuminance"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kIlluminanceErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of an IlluminanceError, one per code, in flash. */
extern utl::ErrorTable<IlluminanceError> const kIlluminanceErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of an IlluminanceError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<IlluminanceError> const& GetErrorTable(IlluminanceError) {
  return kIlluminanceErrors;
}

#endif  // WORDCLOCK_SRC_ILLUMINANCE_ILLUMINANCEERROR_H_
