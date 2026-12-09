// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the clock did not take a time or a mode.
 */

#ifndef WORDCLOCK_SRC_CLOCK_CLOCKERROR_H_
#define WORDCLOCK_SRC_CLOCK_CLOCKERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the clock did not take a time or a mode. */
enum class ClockError : uint8_t {
  kInvalidTime, /*!< The hour is above 23 or the minute above 59. */
  kInvalidMode, /*!< The mode is not one of Clock::ModeType. */
  kCount,       /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"clock"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kClockErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a ClockError, one per code, in flash. */
extern utl::ErrorTable<ClockError> const kClockErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a ClockError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<ClockError> const& GetErrorTable(ClockError) { return kClockErrors; }

#endif  // WORDCLOCK_SRC_CLOCK_CLOCKERROR_H_
