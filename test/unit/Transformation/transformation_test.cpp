// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The shifts of the display, by a pixel in each direction.

#include "Transformation/transformation.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include "Display.h"
#include "test/support/display_grid.h"
#include "test/support/fixtures/unit/Transformation/transformation_fixture.h"
#include "test/support/printers.h"
#include "utl/index_error.h"

namespace {

/*!
 * Test that every shift, of the whole grid and of a row or a column, with and without rotating,
 * moves every pixel by one, and that a row and a column off the grid are refused.
 *
 * - The whole grid, in each direction: every pixel one row or column further.
 * - A row or a column on its own, in each direction: that line moved, the rest as it was.
 * - A row and a column off the grid: refused, nothing moved.
 */
TEST_F(TransformationTest, MovesEveryPixelByOneOnAShift) {
  GridType const pattern{Pattern()};

  for (bool const rotate : {false, true}) {
    WriteGrid(pattern);
    transformation::ShiftRight(rotate);
    EXPECT_EQ(ReadGrid(), Shifted(pattern, 0, 1, rotate))
        << "a shift to the right must move every pixel one column";
    WriteGrid(pattern);
    transformation::ShiftLeft(rotate);
    EXPECT_EQ(ReadGrid(), Shifted(pattern, 0, -1, rotate))
        << "a shift to the left must move every pixel one column";
    WriteGrid(pattern);
    transformation::ShiftDown(rotate);
    EXPECT_EQ(ReadGrid(), Shifted(pattern, 1, 0, rotate))
        << "a shift down must move every pixel one row";
    WriteGrid(pattern);
    transformation::ShiftUp(rotate);
    EXPECT_EQ(ReadGrid(), Shifted(pattern, -1, 0, rotate))
        << "a shift up must move every pixel one row";

    // The first and the last line, where the edge is, and one in between.
    for (uint8_t const row : {uint8_t{0u}, uint8_t{4u}, uint8_t{kRows - 1u}}) {
      WriteGrid(pattern);
      EXPECT_TRUE(transformation::ShiftRowRight(row, rotate).IsOk() &&
                  (ReadGrid() == ShiftedRow(pattern, row, 1, rotate)))
          << "a row must shift right on its own";
      WriteGrid(pattern);
      EXPECT_TRUE(transformation::ShiftRowLeft(row, rotate).IsOk() &&
                  (ReadGrid() == ShiftedRow(pattern, row, -1, rotate)))
          << "a row must shift left on its own";
    }
    for (uint8_t const column : {uint8_t{0u}, uint8_t{3u}, uint8_t{kColumns - 1u}}) {
      WriteGrid(pattern);
      EXPECT_TRUE(transformation::ShiftColumnDown(column, rotate).IsOk() &&
                  (ReadGrid() == ShiftedColumn(pattern, column, 1, rotate)))
          << "a column must shift down on its own";
      WriteGrid(pattern);
      EXPECT_TRUE(transformation::ShiftColumnUp(column, rotate).IsOk() &&
                  (ReadGrid() == ShiftedColumn(pattern, column, -1, rotate)))
          << "a column must shift up on its own";
    }
  }

  WriteGrid(pattern);
  EXPECT_TRUE((transformation::ShiftRowRight(kRows) == utl::IndexError::kOutOfRange) &&
              (transformation::ShiftRowLeft(kRows) == utl::IndexError::kOutOfRange))
      << "a row off the grid must be refused";
  EXPECT_TRUE((transformation::ShiftColumnDown(kColumns) == utl::IndexError::kOutOfRange) &&
              (transformation::ShiftColumnUp(kColumns) == utl::IndexError::kOutOfRange))
      << "and so must a column";
  EXPECT_EQ(ReadGrid(), pattern) << "with nothing moved";

  Display::GetInstance().Clear();
}

}  // namespace
