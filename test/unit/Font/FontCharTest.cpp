// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// A glyph's rows and columns, and what a glyph answers for one past it.

#include "FontChar.h"

#include <gtest/gtest.h>

#include "test/support/printers.h"
#include "utl/index_error.h"
#include "utl/result.h"

namespace {

/*!
 * Test that a row or a column past a glyph, read the checked way, is refused with the index error,
 * so a caller cannot miss that it read nothing. The unchecked row reads the same bytes, for the
 * text that walks the rows up to the font's height.
 *
 * - A glyph of rows: a row read back, a row past it refused, the unchecked row the same as the
 *   checked one.
 * - A glyph of columns: a column read back, a column past it refused.
 */
TEST(FontCharTest, RefusesARowOrAColumnPastTheGlyph) {
  using Glyph = FontCharHorizontal<uint16_t, 3u>;
  Glyph const rows{2u, {0b11u, 0b01u, 0b10u}};
  utl::Result<uint16_t> const row{rows.GetRowAt(0u)};

  EXPECT_TRUE(row.IsOk() && (row.value() == 0b11u)) << "a row of the glyph must read back";
  EXPECT_EQ(rows.GetRowAt(3u).status(), utl::IndexError::kOutOfRange)
      << "a row past the glyph must be refused as out of range";
  EXPECT_TRUE((Glyph::GetNumberOfRows() == 3u) && (rows.GetRow(2u) == 0b10u))
      << "the unchecked row must read the same as the checked one";

  FontCharVertical<uint16_t, 3u> const columns{2u, {0b11u, 0b01u, 0b10u}};
  utl::Result<uint16_t> const column{columns.GetColumn(2u)};

  EXPECT_TRUE(column.IsOk() && (column.value() == 0b10u)) << "a column of the glyph must read back";
  EXPECT_EQ(columns.GetColumn(3u).status(), utl::IndexError::kOutOfRange)
      << "a column past the glyph must be refused as out of range";
}

}  // namespace
