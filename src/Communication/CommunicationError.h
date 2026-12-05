// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why a command line or one of its options was not taken.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_COMMUNICATIONERROR_H_
#define WORDCLOCK_SRC_COMMUNICATION_COMMUNICATIONERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why a command line or one of its options was not taken. */
enum class CommunicationError : uint8_t {
  kNoCharacters, /*!< Nothing was given to take. */
  kBufferFull,   /*!< The line or the buffer is full. */
  kIncomplete,   /*!< An option came without the one it belongs with. */
};

/*!
 * \brief The name of the group, `"communication"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kCommunicationErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of a CommunicationError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(CommunicationError) {
  return utl::ErrorGroup{kCommunicationErrorGroup};
}

#endif  // WORDCLOCK_SRC_COMMUNICATION_COMMUNICATIONERROR_H_
