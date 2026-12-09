// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The Courier New font, 7 columns by 10 rows.
 */

#ifndef WORDCLOCK_SRC_FONT_FONTCOURIERNEW7X10_H_
#define WORDCLOCK_SRC_FONT_FONTCOURIERNEW7X10_H_

#include <stdint.h>

#include "Font.h"
#include "FontChar.h"

/*!
 * \brief The Courier New font, 7 columns by 10 rows, packed by rows into a `uint8_t` each.
 *
 * Its table holds the glyphs of the ASCII codes 32 to 127 at the indices 0 to 95, then those of
 * the umlauts, Latin-1 0xC4, 0xD6, 0xDC, 0xE4, 0xF6 and 0xFC, at 96 to 101, and that of the degree
 * sign, Latin-1 0xB0, at 102. Text maps a character to its index. docs/fonts.md says how the
 * table is made.
 */
class FontCourierNew7x10 {
 public:
  static constexpr uint8_t kWidth{7u};       /*!< The width of the font in columns. */
  static constexpr uint8_t kHeight{10u};     /*!< The height of the font in rows. */
  static constexpr uint8_t kTableSize{103u}; /*!< The number of glyphs in the table. */

  /*! \brief How the table is packed: a word per row. */
  static constexpr Orientation kOrientation{Orientation::kOrientationHorizontal};

  /*! \brief A glyph of the font, as the table holds it. */
  using FontCharType = FontCharHorizontal<uint8_t, kHeight>;

  /*! \brief Not made: a font is its table, which is static. */
  FontCourierNew7x10() = delete;

  /*!
   * \brief Copies the glyph at `index` into `font_char`.
   *
   * \param[in] index The index of the glyph in the table.
   * \param[out] font_char The glyph.
   * \return Ok, or utl::IndexError::kOutOfRange if `index` lies past the end of the table;
   *         `font_char` is then left as it was.
   */
  static utl::Status GetChar(uint8_t index, FontCharType& font_char) {
    return Font<FontCharType, kTableSize>::GetChar(kFontTable, index, font_char);
  }

 private:
  // The name each line of the table in FontCourierNew7x10.cpp is written with.
  using FontTableElementType = FontCharType;
  using FontTableType = Font<FontCharType, kTableSize>::FontTableType;

  // NOLINTNEXTLINE(bugprone-dynamic-static-initializers): defined constant in the source
  static FontTableType const kFontTable;
};

#endif  // WORDCLOCK_SRC_FONT_FONTCOURIERNEW7X10_H_
