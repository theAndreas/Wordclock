// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the display manager did not draw.
 */

#ifndef WORDCLOCK_SRC_DISPLAYMANAGER_DISPLAYMANAGERERROR_H_
#define WORDCLOCK_SRC_DISPLAYMANAGER_DISPLAYMANAGERERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the display manager did not draw. */
enum class DisplayManagerError : uint8_t {
  kOverlayShowing, /*!< An overlay shows, which the clock does not draw over. */
  kCount,          /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"display-manager"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kDisplayManagerErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a DisplayManagerError, one per code, in flash. */
extern utl::ErrorTable<DisplayManagerError> const kDisplayManagerErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a DisplayManagerError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<DisplayManagerError> const& GetErrorTable(DisplayManagerError) {
  return kDisplayManagerErrors;
}

#endif  // WORDCLOCK_SRC_DISPLAYMANAGER_DISPLAYMANAGERERROR_H_
