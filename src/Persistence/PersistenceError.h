// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the stored configuration was not applied.
 */

#ifndef WORDCLOCK_SRC_PERSISTENCE_PERSISTENCEERROR_H_
#define WORDCLOCK_SRC_PERSISTENCE_PERSISTENCEERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why the stored configuration was not applied. */
enum class PersistenceError : uint8_t {
  kInvalidFormat, /*!< The blob is not of this format: its magic, version or checksum is wrong. */
};

/*!
 * \brief The name of the group, `"persistence"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kPersistenceErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of a PersistenceError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(PersistenceError) {
  return utl::ErrorGroup{kPersistenceErrorGroup};
}

#endif  // WORDCLOCK_SRC_PERSISTENCE_PERSISTENCEERROR_H_
