// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the machine the clock runs on did not answer or do what was asked.
 */

#ifndef WORDCLOCK_SRC_SYSTEM_SYSTEMERROR_H_
#define WORDCLOCK_SRC_SYSTEM_SYSTEMERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the machine the clock runs on did not answer or do what was asked. */
enum class SystemError : uint8_t {
  kUnsupported,   /*!< The backend cannot do it, as a board with no network. */
  kNotJoined,     /*!< The clock is on no network. */
  kNotConfigured, /*!< No network is configured. */
  kInvalidString, /*!< A string is missing, or longer than its buffer or the store takes. */
  kNotStored,     /*!< The store could not be opened or did not take the value. */
  kNotFound,      /*!< Nothing is stored under the key. */
  kRefused,       /*!< The framework refused to do it. */
  kCount,         /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"system"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kSystemErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a SystemError, one per code, in flash. */
extern utl::ErrorTable<SystemError> const kSystemErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a SystemError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<SystemError> const& GetErrorTable(SystemError) { return kSystemErrors; }

#endif  // WORDCLOCK_SRC_SYSTEM_SYSTEMERROR_H_
