// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the real-time clock did not take a time or a date, or could not be read.
 */

#ifndef WORDCLOCK_SRC_REALTIMECLOCK_REALTIMECLOCKERROR_H_
#define WORDCLOCK_SRC_REALTIMECLOCK_REALTIMECLOCKERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why the real-time clock did not take a time or a date, or could not be read. */
enum class RealTimeClockError : uint8_t {
  kInvalidTime,       /*!< The hour is above 23, or the minute or the second above 59. */
  kInvalidDate,       /*!< The year, the month or the day lies outside its range. */
  kOscillatorStopped, /*!< The chip's oscillator stood still, so what it counted is nothing. */
};

/*!
 * \brief The name of the group, `"real-time-clock"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kRealTimeClockErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of a RealTimeClockError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(RealTimeClockError) {
  return utl::ErrorGroup{kRealTimeClockErrorGroup};
}

#endif  // WORDCLOCK_SRC_REALTIMECLOCK_REALTIMECLOCKERROR_H_
