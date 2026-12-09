// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why a command line or one of its options was not taken.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_COMMUNICATIONERROR_H_
#define WORDCLOCK_SRC_COMMUNICATION_COMMUNICATIONERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why a command line or one of its options was not taken. */
enum class CommunicationError : uint8_t {
  kNoCharacters, /*!< Nothing was given to take. */
  kBufferFull,   /*!< The line or the buffer is full. */
  kIncomplete,   /*!< An option came without the one it belongs with. */
  kCount,        /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"communication"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kCommunicationErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a CommunicationError, one per code, in flash. */
extern utl::ErrorTable<CommunicationError> const kCommunicationErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a CommunicationError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<CommunicationError> const& GetErrorTable(CommunicationError) {
  return kCommunicationErrors;
}

#endif  // WORDCLOCK_SRC_COMMUNICATION_COMMUNICATIONERROR_H_
