// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the display manager did not draw.
 */

#ifndef WORDCLOCK_SRC_DISPLAYMANAGER_DISPLAYMANAGERERROR_H_
#define WORDCLOCK_SRC_DISPLAYMANAGER_DISPLAYMANAGERERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why the display manager did not draw. */
enum class DisplayManagerError : uint8_t {
  kOverlayShowing, /*!< An overlay shows, which the clock does not draw over. */
};

/*!
 * \brief The name of the group, `"display-manager"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kDisplayManagerErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of a DisplayManagerError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(DisplayManagerError) {
  return utl::ErrorGroup{kDisplayManagerErrorGroup};
}

#endif  // WORDCLOCK_SRC_DISPLAYMANAGER_DISPLAYMANAGERERROR_H_
