// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the clock did not take a time or a mode.
 */

#ifndef WORDCLOCK_SRC_CLOCK_CLOCKERROR_H_
#define WORDCLOCK_SRC_CLOCK_CLOCKERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why the clock did not take a time or a mode. */
enum class ClockError : uint8_t {
  kInvalidTime, /*!< The hour is above 23 or the minute above 59. */
  kInvalidMode, /*!< The mode is not one of Clock::ModeType. */
};

/*!
 * \brief The name of the group, `"clock"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kClockErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of a ClockError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(ClockError) { return utl::ErrorGroup{kClockErrorGroup}; }

#endif  // WORDCLOCK_SRC_CLOCK_CLOCKERROR_H_
