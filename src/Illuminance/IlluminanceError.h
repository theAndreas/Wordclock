// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the light sensor did not take a setting or a calibration.
 */

#ifndef WORDCLOCK_SRC_ILLUMINANCE_ILLUMINANCEERROR_H_
#define WORDCLOCK_SRC_ILLUMINANCE_ILLUMINANCEERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why the light sensor did not take a setting or a calibration. */
enum class IlluminanceError : uint8_t {
  kNotReady,               /*!< The sensor is not set up yet, or none is fitted. */
  kInvalidMode,            /*!< The mode is ModeType::kNone. */
  kInvalidMeasurementTime, /*!< The measurement time lies outside the range the sensor takes. */
};

/*!
 * \brief The name of the group, `"illuminance"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kIlluminanceErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of an IlluminanceError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(IlluminanceError) {
  return utl::ErrorGroup{kIlluminanceErrorGroup};
}

#endif  // WORDCLOCK_SRC_ILLUMINANCE_ILLUMINANCEERROR_H_
