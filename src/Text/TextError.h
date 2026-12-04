// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why Text did not draw a character.
 */

#ifndef WORDCLOCK_SRC_TEXT_TEXTERROR_H_
#define WORDCLOCK_SRC_TEXT_TEXTERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why Text did not draw a character. */
enum class TextError : uint8_t {
  kNoGlyph,        /*!< The character has no glyph in the fonts. */
  kFontNotBuiltIn, /*!< The font is not built in, by its TEXT_SUPPORT_FONT_*. */
};

/*!
 * \brief The name of the group, `"text"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kTextErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of a TextError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(TextError) { return utl::ErrorGroup{kTextErrorGroup}; }

#endif  // WORDCLOCK_SRC_TEXT_TEXTERROR_H_
