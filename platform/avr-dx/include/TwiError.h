// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why a transfer on the TWI bus failed.
 */

#ifndef WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_TWIERROR_H_
#define WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_TWIERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why a transfer on the TWI bus failed. */
enum class TwiError : uint8_t {
  kNotInitialised, /*!< Twi::Init() has not run. */
  kNothingToRead,  /*!< A read of no bytes was asked for. */
  kNoAcknowledge,  /*!< The device did not acknowledge its address or a byte. */
  kBusError,       /*!< The arbitration was lost or the bus reported an error. */
  kTimeout,        /*!< The bus did not report a byte as sent or received in time. */
  kCount,          /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"twi"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kTwiErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a TwiError, one per code, in flash. */
extern utl::ErrorTable<TwiError> const kTwiErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a TwiError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<TwiError> const& GetErrorTable(TwiError) { return kTwiErrors; }

#endif  // WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_TWIERROR_H_
