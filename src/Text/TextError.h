// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why Text did not draw a character.
 */

#ifndef WORDCLOCK_SRC_TEXT_TEXTERROR_H_
#define WORDCLOCK_SRC_TEXT_TEXTERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why Text did not draw a character. */
enum class TextError : uint8_t {
  kNoGlyph,        /*!< The character has no glyph in the fonts. */
  kFontNotBuiltIn, /*!< The font is not built in, by its TEXT_SUPPORT_FONT_*. */
  kCount,          /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"text"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kTextErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of a TextError, one per code, in flash. */
extern utl::ErrorTable<TextError> const kTextErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of a TextError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<TextError> const& GetErrorTable(TextError) { return kTextErrors; }

#endif  // WORDCLOCK_SRC_TEXT_TEXTERROR_H_
