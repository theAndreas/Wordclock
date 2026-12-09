// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the store of a backend did not read, write or clear the blob of the settings.
 */

#ifndef WORDCLOCK_SRC_PERSISTENCE_STORAGEERROR_H_
#define WORDCLOCK_SRC_PERSISTENCE_STORAGEERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the store of a backend did not read, write or clear the blob of the settings. */
enum class StorageError : uint8_t {
  kInvalidBlob, /*!< The buffer is null, or the size is 0 or above the store's capacity. */
  kUnavailable, /*!< The store could not be opened. */
  kNotFound,    /*!< No blob of the size asked for is stored. */
  kNotStored,   /*!< The blob did not reach the store whole. */
  kNotRemoved,  /*!< The blob could not be removed. */
  kCount,       /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"storage"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kStorageErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a StorageError, one per code, in flash. */
extern utl::ErrorTable<StorageError> const kStorageErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a StorageError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<StorageError> const& GetErrorTable(StorageError) {
  return kStorageErrors;
}

#endif  // WORDCLOCK_SRC_PERSISTENCE_STORAGEERROR_H_
