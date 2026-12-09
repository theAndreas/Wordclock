// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the stored configuration was not applied.
 */

#ifndef WORDCLOCK_SRC_PERSISTENCE_PERSISTENCEERROR_H_
#define WORDCLOCK_SRC_PERSISTENCE_PERSISTENCEERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the stored configuration was not applied. */
enum class PersistenceError : uint8_t {
  kInvalidFormat, /*!< The blob is not of this format: its magic, version or checksum is wrong. */
  kCount,         /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"persistence"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kPersistenceErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a PersistenceError, one per code, in flash. */
extern utl::ErrorTable<PersistenceError> const kPersistenceErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a PersistenceError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<PersistenceError> const& GetErrorTable(PersistenceError) {
  return kPersistenceErrors;
}

#endif  // WORDCLOCK_SRC_PERSISTENCE_PERSISTENCEERROR_H_
