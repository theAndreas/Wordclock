// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why an overlay did not take a setting, start or end.
 */

#ifndef WORDCLOCK_SRC_OVERLAY_OVERLAYERROR_H_
#define WORDCLOCK_SRC_OVERLAY_OVERLAYERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why an overlay did not take a setting, start or end. */
enum class OverlayError : uint8_t {
  kInvalidPeriod,    /*!< The period is 0. */
  kInvalidEndurance, /*!< The endurance is 0. */
  kInvalidFont,      /*!< The font is none of Text::FontType. */
  kSwitchedOff,      /*!< The overlay is switched off. */
  kNothingToShow,    /*!< The overlay has nothing to show, as the temperature without a reading. */
  kBusy,             /*!< An overlay shows already. */
  kNoneShowing,      /*!< No overlay shows. */
  kInvalidTime,      /*!< The hour or the minute is none of a day. */
  kInvalidPiece,     /*!< The piece is none of Showpiece::PieceType. */
  kCount,            /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"overlay"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kOverlayErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of an OverlayError, one per code, in flash. */
extern utl::ErrorTable<OverlayError> const kOverlayErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of an OverlayError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<OverlayError> const& GetErrorTable(OverlayError) {
  return kOverlayErrors;
}

#endif  // WORDCLOCK_SRC_OVERLAY_OVERLAYERROR_H_
