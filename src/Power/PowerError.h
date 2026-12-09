// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the supply of the LED strip was not switched.
 */

#ifndef WORDCLOCK_SRC_POWER_POWERERROR_H_
#define WORDCLOCK_SRC_POWER_POWERERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the supply of the LED strip was not switched. */
enum class PowerError : uint8_t {
  kNoSwitch, /*!< No switch is fitted, as PowerSwitch::IsFitted() says. */
  kCount,    /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"power"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kPowerErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a PowerError, one per code, in flash. */
extern utl::ErrorTable<PowerError> const kPowerErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a PowerError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<PowerError> const& GetErrorTable(PowerError) { return kPowerErrors; }

#endif  // WORDCLOCK_SRC_POWER_POWERERROR_H_
