// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief A font's glyph table and the one place that reads it.
 */

#ifndef WORDCLOCK_SRC_FONT_FONT_H_
#define WORDCLOCK_SRC_FONT_FONT_H_

#include "WordclockPlatform.h"
#include "utl/array.h"
#include "utl/index_error.h"
#include "utl/status.h"

/*! \brief How a font's table is packed: one word per pixel row, or one per pixel column. */
enum class Orientation : uint8_t {
  kOrientationHorizontal, /*!< One word per pixel row, as FontCharHorizontal holds it. */
  kOrientationVertical,   /*!< One word per pixel column, as FontCharVertical holds it. */
  kOrientationNone        /*!< No packing, for a font that is not built in. */
};

/*!
 * \brief A glyph table and the one read of it: by index, out of flash, refused past the end.
 *
 * A font such as FontSprite5x8 holds its table as a static member and reads it through
 * GetChar(). Nothing derives from this class and nothing makes one: a font used to derive from it
 * and hand it a reference to its table, which cost every font object a pointer to a table that is
 * static anyway.
 *
 * \tparam FontCharType The type of a glyph, a FontCharHorizontal or a FontCharVertical.
 * \tparam FontTableSize The number of glyphs in the table.
 */
template <typename FontCharType, uint8_t FontTableSize>
class Font {
 public:
  /*! \brief The glyph table: one glyph per index, from 0. */
  using FontTableType = utl::array<FontCharType, FontTableSize>;

  /*! \brief Not made: the class only groups the table's type and its read. */
  Font() = delete;

  /*!
   * \brief Copies the glyph at `index` of `font_table` into `font_char`.
   *
   * The tables are declared PROGMEM, so the copy is memcpy_P. An out parameter rather than a
   * utl::Result: memcpy_P writes the glyph straight into the caller's object. A Result cost
   * hundreds of bytes of flash over the five fonts read inline, and filling it in place won back
   * only a fifth of them: the rest is the Result itself, handed back through registers and the
   * inliner, and a union in it changed nothing either.
   *
   * \param[in] font_table The glyph table, in flash.
   * \param[in] index The index of the glyph in the table.
   * \param[out] font_char The glyph.
   * \return Ok, or utl::IndexError::kOutOfRange if `index` lies past the end of the table;
   *         `font_char` is then left as it was.
   */
  static utl::Status GetChar(FontTableType const& font_table, uint8_t index,
                             FontCharType& font_char) {
    if (!IsIndexValid(index)) {
      return utl::IndexError::kOutOfRange;
    }
    // memcpy_P() rather than utl::flash_span, whose element by value cost the AVR 444 bytes of
    // flash here, measured.
    // NOLINTNEXTLINE(bugprone-unsafe-functions)
    memcpy_P(&font_char, &font_table[index], sizeof(font_char));
    return utl::Status::Ok();
  }

  /*!
   * \brief Returns whether `index` is the index of a glyph of the table.
   *
   * \param[in] index The index.
   * \return True if `index` lies below FontTableSize.
   */
  static constexpr bool IsIndexValid(uint8_t index) { return index < FontTableSize; }
};

#endif  // WORDCLOCK_SRC_FONT_FONT_H_
