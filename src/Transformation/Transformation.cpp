// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The shifts of the display, of one row and of one column.
 */

#include "Transformation.h"

#include "Display.h"
#include "utl/index_error.h"

/*
 * Each shift of one row or column checks its position once, before it writes: every pixel it
 * writes then lies on the grid, so none of the writes can fail, and none is asked.
 */

void Transformation::ShiftLeft(bool rotate) {
  for (byte row = 0u; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    ShiftRowLeft(row, rotate);
  }
}

utl::Status Transformation::ShiftRowLeft(byte row, bool rotate) {
  if (row >= DISPLAY_NUMBER_OF_ROWS) {
    return utl::IndexError::kOutOfRange;
  }
  Display& display{Display::GetInstance()};
  bool const first_pixel_value{display.GetPixel(0u, row)};

  for (byte column = 0u; column < DISPLAY_NUMBER_OF_COLUMNS - 1u; column++) {
    display.WritePixel(column, row, display.GetPixel(column + 1u, row));
  }
  display.WritePixel(DISPLAY_NUMBER_OF_COLUMNS - 1u, row, rotate && first_pixel_value);
  return utl::Status::Ok();
}

void Transformation::ShiftRight(bool rotate) {
  for (byte row = 0u; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    ShiftRowRight(row, rotate);
  }
}

utl::Status Transformation::ShiftRowRight(byte row, bool rotate) {
  if (row >= DISPLAY_NUMBER_OF_ROWS) {
    return utl::IndexError::kOutOfRange;
  }
  Display& display{Display::GetInstance()};
  bool const last_pixel_value{display.GetPixel(DISPLAY_NUMBER_OF_COLUMNS - 1u, row)};

  for (byte column = DISPLAY_NUMBER_OF_COLUMNS - 1u; column > 0u; column--) {
    display.WritePixel(column, row, display.GetPixel(static_cast<byte>(column - 1u), row));
  }
  display.WritePixel(0u, row, rotate && last_pixel_value);
  return utl::Status::Ok();
}

void Transformation::ShiftUp(bool rotate) {
  for (byte column = 0u; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    ShiftColumnUp(column, rotate);
  }
}

utl::Status Transformation::ShiftColumnUp(byte column, bool rotate) {
  if (column >= DISPLAY_NUMBER_OF_COLUMNS) {
    return utl::IndexError::kOutOfRange;
  }
  Display& display{Display::GetInstance()};
  bool const first_pixel_value{display.GetPixel(column, 0u)};

  for (byte row = 0u; row < DISPLAY_NUMBER_OF_ROWS - 1u; row++) {
    display.WritePixel(column, row, display.GetPixel(column, row + 1u));
  }
  display.WritePixel(column, DISPLAY_NUMBER_OF_ROWS - 1u, rotate && first_pixel_value);
  return utl::Status::Ok();
}

void Transformation::ShiftDown(bool rotate) {
  for (byte column = 0u; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    ShiftColumnDown(column, rotate);
  }
}

utl::Status Transformation::ShiftColumnDown(byte column, bool rotate) {
  if (column >= DISPLAY_NUMBER_OF_COLUMNS) {
    return utl::IndexError::kOutOfRange;
  }
  Display& display{Display::GetInstance()};
  bool const last_pixel_value{display.GetPixel(column, DISPLAY_NUMBER_OF_ROWS - 1u)};

  for (byte row = DISPLAY_NUMBER_OF_ROWS - 1u; row > 0u; row--) {
    display.WritePixel(column, row, display.GetPixel(column, static_cast<byte>(row - 1u)));
  }
  display.WritePixel(column, 0u, rotate && last_pixel_value);
  return utl::Status::Ok();
}
