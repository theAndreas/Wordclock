// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The hearts of the heartbeat, and the steps of a beat.
 */

#include "Heartbeat.h"

#include "Display.h"
#include "Pixel.h"
#include "utl/array.h"
#include "utl/bit.h"

namespace {
/* A heart as the rows of the display from the top, bit n for column n. */
using HeartType = utl::array<Display::PixelRowType, DISPLAY_NUMBER_OF_ROWS>;

constexpr HeartType kLargeHeart{{
    0x000u,  // ...........
    0x18Cu,  // ..##...##..
    0x3DEu,  // .####.####.
    0x3FEu,  // .#########.
    0x3FEu,  // .#########.
    0x1FCu,  // ..#######..
    0x0F8u,  // ...#####...
    0x070u,  // ....###....
    0x020u,  // .....#.....
    0x000u,  // ...........
}};
constexpr HeartType kSmallHeart{{
    0x000u,  // ...........
    0x000u,  // ...........
    0x000u,  // ...........
    0x0D8u,  // ...##.##...
    0x0F8u,  // ...#####...
    0x070u,  // ....###....
    0x020u,  // .....#.....
    0x000u,  // ...........
    0x000u,  // ...........
    0x000u,  // ...........
}};

struct BeatStepType {
  bool is_large;
  uint8_t brightness;
};

/* Two pulses, the heart large and bright in each, and the rest up to the next beat. */
constexpr utl::array<BeatStepType, 8u> kBeat{{{true, 255u},
                                              {false, 160u},
                                              {true, 255u},
                                              {false, 160u},
                                              {false, 110u},
                                              {false, 70u},
                                              {false, 70u},
                                              {false, 70u}}};

/*
 * In a colour of its own, though it is the display's: a step of the colour cycle or a change of the
 * brightness would otherwise write the pixels anew at full, and the pulses would be lost.
 */
void DrawHeart(HeartType const& heart, uint8_t brightness) {
  Pixel color{Display::GetInstance().GetColorToShow()};
  color.DimmPixel(brightness);

  for (uint8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (utl::Bit<Display::PixelRowType>::ReadBit(heart[row], column)) {
        // On the grid, as the loops walk it.
        static_cast<void>(Display::GetInstance().SetPixelInColor(column, row, color));
      }
    }
  }
}
}  // namespace

void Heartbeat::Step() {
  BeatStepType const& beat_step{kBeat[step_]};

  Display::GetInstance().Clear();
  DrawHeart(beat_step.is_large ? kLargeHeart : kSmallHeart, beat_step.brightness);
  step_ = static_cast<uint8_t>((step_ + 1u) % kBeat.size());
}
