// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the LED strip of a backend did not take a frame.
 */

#ifndef WORDCLOCK_SRC_PIXELS_PIXELSERROR_H_
#define WORDCLOCK_SRC_PIXELS_PIXELSERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the LED strip of a backend did not take a frame. */
enum class PixelsError : uint8_t {
  kNotInitialised, /*!< Init() has not set up the driver, or could not. */
  kBusy,           /*!< The previous frame was still going out. */
  kNotSent,        /*!< The driver refused the frame. */
  kCount,          /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"pixels"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kPixelsErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a PixelsError, one per code, in flash. */
extern utl::ErrorTable<PixelsError> const kPixelsErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a PixelsError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<PixelsError> const& GetErrorTable(PixelsError) { return kPixelsErrors; }

#endif  // WORDCLOCK_SRC_PIXELS_PIXELSERROR_H_
