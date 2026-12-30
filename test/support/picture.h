// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * The display as a picture in the source of a test: a string for each row from the top, '#' for a
 * lit pixel and '.' for a dark one.
 */
#ifndef WORDCLOCK_TEST_SUPPORT_PICTURE_H_
#define WORDCLOCK_TEST_SUPPORT_PICTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <cstddef>
#include <string>
#include <vector>

#include "Display.h"
#include "test/support/clock_face.h"

using PictureType = std::vector<std::string>;

inline PictureType ReadPicture() {
  PictureType picture(DISPLAY_NUMBER_OF_ROWS, std::string(DISPLAY_NUMBER_OF_COLUMNS, '.'));
  for (uint8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (Display::GetInstance().GetPixel(column, row)) {
        picture[row][column] = '#';
      }
    }
  }
  return picture;
}

// Shows `rows` from the row `top` on, on a display that is dark otherwise.
inline void DrawRows(uint8_t top, PictureType const& rows) {
  Display::GetInstance().Clear();
  for (std::size_t row{0u}; row < rows.size(); row++) {
    for (std::size_t column{0u}; column < rows[row].size(); column++) {
      EXPECT_TRUE(Display::GetInstance()
                      .WritePixel(static_cast<uint8_t>(column), static_cast<uint8_t>(top + row),
                                  rows[row][column] == '#')
                      .IsOk())
          << "the picture must fit the display";
    }
  }
}

// The picture of the display after each of `count` steps of `animation`.
template <typename AnimationType>
std::vector<PictureType> TakeSteps(AnimationType& animation, int count) {
  std::vector<PictureType> steps{};
  for (int step{0}; step < count; step++) {
    animation.Task();
    steps.push_back(ReadPicture());
  }
  return steps;
}

// What each of `steps` shows in `row`.
inline PictureType RowOf(std::vector<PictureType> const& steps, std::size_t row) {
  PictureType rows{};
  for (PictureType const& picture : steps) {
    rows.push_back(picture[row]);
  }
  return rows;
}

// The rows of `picture` from the row `top` on.
inline PictureType RowsFrom(PictureType const& picture, int top) {
  return PictureType{picture.begin() + top, picture.end()};
}

// The number of lit pixels of `picture`.
inline int CountLit(PictureType const& picture) {
  int lit{0};
  for (std::string const& row : picture) {
    for (char const pixel : row) {
      lit += (pixel == '#') ? 1 : 0;
    }
  }
  return lit;
}

// The picture of ES IST ZEHN UHR, the time the cases run to, whose words share no column but two.
inline PictureType TenOClock() {
  return {"##.###.....", "...........", "...........", "...........", "...........",
          "...........", "...........", "...........", ".....####..", "........###"};
}

#endif  // WORDCLOCK_TEST_SUPPORT_PICTURE_H_
