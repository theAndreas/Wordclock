// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The shifts of the display, of one row and of one column.
 */

#include "Transformation/transformation.h"

#include "Display.h"
#include "utl/index_error.h"

namespace transformation {

/*
 * Each shift of one row or column checks its position once, before it writes: every pixel it
 * writes then lies on the grid, so none of the writes can fail, and none is asked.
 */

void ShiftLeft(bool rotate) {
  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    ShiftRowLeft(static_cast<uint8_t>(row), rotate);
  }
}

utl::Status ShiftRowLeft(uint8_t row, bool rotate) {
  if (row >= DISPLAY_NUMBER_OF_ROWS) {
    return utl::IndexError::kOutOfRange;
  }
  Display& display{Display::GetInstance()};
  bool const first_pixel_value{display.GetPixel(0u, row)};

  for (uint_fast8_t column{0u}; column < (DISPLAY_NUMBER_OF_COLUMNS - 1u); column++) {
    display.WritePixel(static_cast<uint8_t>(column), row,
                       display.GetPixel(static_cast<uint8_t>(column + 1u), row));
  }
  display.WritePixel(DISPLAY_NUMBER_OF_COLUMNS - 1u, row, rotate && first_pixel_value);
  return utl::Status::Ok();
}

void ShiftRight(bool rotate) {
  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    ShiftRowRight(static_cast<uint8_t>(row), rotate);
  }
}

utl::Status ShiftRowRight(uint8_t row, bool rotate) {
  if (row >= DISPLAY_NUMBER_OF_ROWS) {
    return utl::IndexError::kOutOfRange;
  }
  Display& display{Display::GetInstance()};
  bool const last_pixel_value{display.GetPixel(DISPLAY_NUMBER_OF_COLUMNS - 1u, row)};

  for (uint_fast8_t column{DISPLAY_NUMBER_OF_COLUMNS - 1u}; column > 0u; column--) {
    display.WritePixel(static_cast<uint8_t>(column), row,
                       display.GetPixel(static_cast<uint8_t>(column - 1u), row));
  }
  display.WritePixel(0u, row, rotate && last_pixel_value);
  return utl::Status::Ok();
}

void ShiftUp(bool rotate) {
  for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    ShiftColumnUp(static_cast<uint8_t>(column), rotate);
  }
}

utl::Status ShiftColumnUp(uint8_t column, bool rotate) {
  if (column >= DISPLAY_NUMBER_OF_COLUMNS) {
    return utl::IndexError::kOutOfRange;
  }
  Display& display{Display::GetInstance()};
  bool const first_pixel_value{display.GetPixel(column, 0u)};

  for (uint_fast8_t row{0u}; row < (DISPLAY_NUMBER_OF_ROWS - 1u); row++) {
    display.WritePixel(column, static_cast<uint8_t>(row),
                       display.GetPixel(column, static_cast<uint8_t>(row + 1u)));
  }
  display.WritePixel(column, DISPLAY_NUMBER_OF_ROWS - 1u, rotate && first_pixel_value);
  return utl::Status::Ok();
}

void ShiftDown(bool rotate) {
  for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    ShiftColumnDown(static_cast<uint8_t>(column), rotate);
  }
}

utl::Status ShiftColumnDown(uint8_t column, bool rotate) {
  if (column >= DISPLAY_NUMBER_OF_COLUMNS) {
    return utl::IndexError::kOutOfRange;
  }
  Display& display{Display::GetInstance()};
  bool const last_pixel_value{display.GetPixel(column, DISPLAY_NUMBER_OF_ROWS - 1u)};

  for (uint_fast8_t row{DISPLAY_NUMBER_OF_ROWS - 1u}; row > 0u; row--) {
    display.WritePixel(column, static_cast<uint8_t>(row),
                       display.GetPixel(column, static_cast<uint8_t>(row - 1u)));
  }
  display.WritePixel(column, 0u, rotate && last_pixel_value);
  return utl::Status::Ok();
}

}  // namespace transformation
