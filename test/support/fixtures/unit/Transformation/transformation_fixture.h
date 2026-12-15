// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Transformation/transformation_test.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_TRANSFORMATION_TRANSFORMATION_FIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_TRANSFORMATION_TRANSFORMATION_FIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include "Display.h"
#include "test/support/display_grid.h"

// A picture to shift, and the model each shift is checked against.
class TransformationTest : public testing::Test {
 protected:
  static void WriteGrid(GridType const& grid) {
    Display& display{Display::GetInstance()};

    display.Clear();
    for (uint8_t row{0u}; row < kRows; row++) {
      for (uint8_t column{0u}; column < kColumns; column++) {
        if (grid[row][column]) {
          display.SetPixel(column, row);
        }
      }
    }
  }

  /*
   * A picture no shift maps onto itself: the four corners, a pixel off each edge's centre, and
   * the diagonal of a corner. Rotation shows in the corners, a lost row or column in the edges.
   */
  static GridType Pattern() {
    GridType grid{};

    grid[0][0] = true;
    grid[0][kColumns - 1u] = true;
    grid[kRows - 1u][0] = true;
    grid[kRows - 1u][kColumns - 1u] = true;
    grid[0][3] = true;
    grid[4][0] = true;
    grid[kRows - 1u][6] = true;
    grid[2][kColumns - 1u] = true;
    for (uint8_t step{1u}; step < 4u; step++) {
      grid[step][step] = true;
    }
    return grid;
  }

  // The model each shift is checked against: a pixel taken from `step` rows and columns away,
  // and from the opposite edge when rotating, or dark when not.
  // The rows' step before the columns', as the grid is indexed; its two callers pass one as 0.
  // NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
  static GridType Shifted(GridType const& grid, int row_step, int column_step, bool rotate) {
    GridType shifted{};

    for (int row{0}; row < kRows; row++) {
      for (int column{0}; column < kColumns; column++) {
        int from_row{row - row_step};
        int from_column{column - column_step};
        bool const inside{(from_row >= 0) && (from_row < kRows) && (from_column >= 0) &&
                          (from_column < kColumns)};

        if (!inside && !rotate) {
          continue;
        }
        from_row = (from_row + kRows) % kRows;
        from_column = (from_column + kColumns) % kColumns;
        At(shifted, row, column) = At(grid, from_row, from_column);
      }
    }
    return shifted;
  }

  // The same, for one row only; the rest of the grid stays where it was.
  static GridType ShiftedRow(GridType const& grid, int row, int column_step, bool rotate) {
    GridType const whole{Shifted(grid, 0, column_step, rotate)};
    GridType shifted{grid};

    shifted[ToIndex(row)] = whole[ToIndex(row)];
    return shifted;
  }

  // And for one column only.
  static GridType ShiftedColumn(GridType const& grid, int column, int row_step, bool rotate) {
    GridType const whole{Shifted(grid, row_step, 0, rotate)};
    GridType shifted{grid};

    for (uint8_t line{0u}; line < kRows; line++) {
      At(shifted, line, column) = At(whole, line, column);
    }
    return shifted;
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_TRANSFORMATION_TRANSFORMATION_FIXTURE_H_
