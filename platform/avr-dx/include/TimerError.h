// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the timer did not take a setting or a command.
 */

#ifndef WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_TIMERERROR_H_
#define WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_TIMERERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the timer did not take a setting or a command. */
enum class TimerError : uint8_t {
  kAlreadyInitialised, /*!< Init() has run before. */
  kNotInitialised,     /*!< Init() has not run. */
  kInvalidPeriod,      /*!< The period lies outside what the counter reaches. */
  kNotStopped,         /*!< Stop() has not stopped a running timer. */
  kNoCallback,         /*!< The callback is null. */
  kNotRunning,         /*!< The timer is neither running nor stopped. */
  kInvalidDuty,        /*!< The duty lies above kPwmDutyMax. */
  kCount,              /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"timer"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kTimerErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a TimerError, one per code, in flash. */
extern utl::ErrorTable<TimerError> const kTimerErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a TimerError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<TimerError> const& GetErrorTable(TimerError) { return kTimerErrors; }

#endif  // WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_TIMERERROR_H_
