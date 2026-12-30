// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the rainbow.
 */

#include "Rainbow.h"

#include "ColorCycle.h"
#include "Display.h"

namespace {
/* From one diagonal to the next: the display shows some two thirds of the wheel at a time. */
constexpr uint8_t kHuesPerPixel{8u};
}  // namespace

void Rainbow::Step() {
  for (uint8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      unsigned const diagonal{static_cast<unsigned>(column) + row};
      // The wheel closes by the overflow, which the cast is.
      uint8_t const hue{static_cast<uint8_t>(hue_of_corner_ + (diagonal * kHuesPerPixel))};
      // On the grid, as the loops walk it.
      static_cast<void>(
          Display::GetInstance().SetPixelInColor(column, row, ColorCycle::ToColour(hue)));
    }
  }

  hue_of_corner_ = static_cast<uint8_t>(hue_of_corner_ - kHuesPerPixel);
}
