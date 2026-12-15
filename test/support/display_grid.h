// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * The display as a grid of lit and dark pixels, which is what the tests of the shifts and of the
 * roll compare: a pixel is written in the colour the display writes now, so its colour says
 * nothing about where it came from.
 *
 * inline throughout, so every test file can include this and still link, however many
 * translation units.
 */
#ifndef WORDCLOCK_TEST_SUPPORT_DISPLAY_GRID_H_
#define WORDCLOCK_TEST_SUPPORT_DISPLAY_GRID_H_

#include <stdint.h>

#include <array>
#include <cstddef>

#include "Display.h"

using GridType = std::array<std::array<bool, DISPLAY_NUMBER_OF_COLUMNS>, DISPLAY_NUMBER_OF_ROWS>;

inline constexpr uint8_t kRows{DISPLAY_NUMBER_OF_ROWS};
inline constexpr uint8_t kColumns{DISPLAY_NUMBER_OF_COLUMNS};

// The models of the tests count in int, because a step can be negative; an index they reach is
// not.
inline std::size_t ToIndex(int value) { return static_cast<std::size_t>(value); }
inline bool& At(GridType& grid, int row, int column) { return grid[ToIndex(row)][ToIndex(column)]; }
inline bool At(GridType const& grid, int row, int column) {
  return grid[ToIndex(row)][ToIndex(column)];
}

// Whether each pixel is lit.
inline GridType ReadGrid() {
  GridType grid{};

  for (uint8_t row{0u}; row < kRows; row++) {
    for (uint8_t column{0u}; column < kColumns; column++) {
      grid[row][column] = Display::GetInstance().GetPixel(column, row);
    }
  }
  return grid;
}

#endif  // WORDCLOCK_TEST_SUPPORT_DISPLAY_GRID_H_
