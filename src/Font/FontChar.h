// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief One glyph of a font, as rows or as columns of bits.
 */

#ifndef WORDCLOCK_SRC_FONT_FONTCHAR_H_
#define WORDCLOCK_SRC_FONT_FONTCHAR_H_

#include <stdint.h>

#include "utl/array.h"
#include "utl/index_error.h"
#include "utl/result.h"

/*!
 * \brief What every glyph has: its width in columns.
 *
 * FontCharHorizontal and FontCharVertical derive from it and add the pixels.
 */
class FontChar {
 private:
  uint8_t width_;

 protected:
  /*! \brief Makes a glyph zero columns wide. */
  constexpr FontChar() noexcept : width_{0u} {}

  /*!
   * \brief Makes a glyph `width` columns wide.
   *
   * \param[in] width The width in columns.
   */
  explicit constexpr FontChar(uint8_t width) noexcept : width_{width} {}

 public:
  /*! \brief Returns the width of the glyph in columns. */
  [[nodiscard]] uint8_t GetWidth() const { return width_; }
};

/*!
 * \brief A glyph packed by rows: its width and one word per pixel row.
 *
 * The rows count from 0 at the top. Bit 0 of a row is its leftmost pixel; the bits from the
 * glyph's width on are not drawn.
 *
 * \tparam RowType The word of a row, `uint8_t` or `uint16_t`, with a bit per pixel of the row.
 * \tparam RowsSize The number of rows, the height of the font.
 */
template <typename RowType, uint8_t RowsSize>
class FontCharHorizontal : public FontChar {
 private:
  using RowsType = utl::array<RowType, RowsSize>;
  RowsType rows_;

 public:
  /*!
   * \brief Makes a glyph of `width` columns from its rows.
   *
   * \param[in] width The width in columns.
   * \param[in] rows The rows, from the top.
   */
  constexpr FontCharHorizontal(uint8_t width, utl::array<RowType, RowsSize> rows) noexcept
      : FontChar{width}, rows_{rows} {}

  /*! \brief Makes an empty glyph: zero columns wide, every row cleared. */
  constexpr FontCharHorizontal() noexcept : FontChar{0u}, rows_{} {}

  /*! \brief Returns the number of rows, RowsSize: the height of the font. */
  static constexpr uint8_t GetNumberOfRows() { return RowsSize; }

  /*!
   * \brief Returns the row at `index`, unchecked.
   *
   * A horizontal font is as high as its glyphs have rows, so a glyph drawn row by row up to
   * GetNumberOfRows() has nothing to check.
   *
   * \param[in] index The row, counted from 0 at the top.
   * \return The row.
   * \pre `index` < RowsSize.
   */
  [[nodiscard]] RowType GetRow(uint8_t index) const { return rows_[index]; }

  /*!
   * \brief Returns the row at `index`, checked.
   *
   * \param[in] index The row, counted from 0 at the top.
   * \return The row, or utl::IndexError::kOutOfRange if `index` lies past the last row.
   */
  utl::Result<RowType> GetRowAt(uint8_t index) const {
    if (index >= RowsSize) {
      return utl::IndexError::kOutOfRange;
    }
    return GetRow(index);
  }
};

/*!
 * \brief A glyph packed by columns: its width and one word per pixel column.
 *
 * The columns count from 0 at the left; those from the glyph's width on are not drawn. Bit 0 of a
 * column is its top pixel.
 *
 * \tparam ColumnType The word of a column, `uint8_t` or `uint16_t`, with a bit per pixel of the
 *                    column.
 * \tparam ColumnsSize The number of columns, the width of the font.
 */
template <typename ColumnType, uint8_t ColumnsSize>
class FontCharVertical : public FontChar {
 private:
  using ColumnsType = utl::array<ColumnType, ColumnsSize>;
  ColumnsType columns_;

 public:
  /*!
   * \brief Makes a glyph of `width` columns from its columns.
   *
   * \param[in] width The width in columns.
   * \param[in] columns The columns, from the left.
   */
  constexpr FontCharVertical(uint8_t width, utl::array<ColumnType, ColumnsSize> columns) noexcept
      : FontChar{width}, columns_{columns} {}

  /*! \brief Makes an empty glyph: zero columns wide, every column cleared. */
  constexpr FontCharVertical() noexcept : FontChar{0}, columns_{} {}

  /*!
   * \brief Returns the column at `index`.
   *
   * \param[in] index The column, counted from 0 at the left.
   * \return The column, or utl::IndexError::kOutOfRange if `index` lies past the last column.
   */
  utl::Result<ColumnType> GetColumn(uint8_t index) const {
    if (!IsIndexValid(index)) {
      return utl::IndexError::kOutOfRange;
    }
    return columns_[index];
  }

  /*!
   * \brief Returns whether `index` is a column of the glyph.
   *
   * \param[in] index The column.
   * \return True if `index` lies below ColumnsSize.
   */
  static constexpr bool IsIndexValid(uint8_t index) { return index < ColumnsSize; }
};

#endif  // WORDCLOCK_SRC_FONT_FONTCHAR_H_
