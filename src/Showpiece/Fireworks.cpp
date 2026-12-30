// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the fireworks.
 */

#include "Fireworks.h"

#include "Display.h"
#include "Pixel.h"
#include "utl/array.h"

namespace {
constexpr uint8_t kBottomRow{DISPLAY_NUMBER_OF_ROWS - 1u};

/* The steps the second rocket waits: about half a rocket's way */
constexpr uint8_t kSecondRocketDelay{6u};

/*
 * Where the rockets rise. The columns keep one from the edge, so that a burst shows most of its
 * ring, and a step of 5 through 9 of them visits each before one comes again. The rows give three
 * heights. The first rocket rises in the middle.
 */
constexpr uint8_t kFirstColumn{1u};
constexpr uint8_t kMiddleOfColumns{4u};
constexpr uint8_t kNumberOfColumns{DISPLAY_NUMBER_OF_COLUMNS - 2u};
constexpr uint8_t kColumnStep{5u};
constexpr uint8_t kHighestApexRow{2u};
constexpr uint8_t kNumberOfApexRows{3u};
static_assert((kNumberOfColumns % kColumnStep) != 0u,
              "Fireworks: a step that divides the columns would leave some of them out");

/* The brightness of the sparks at each radius from 1 on; with the last the burst is over. */
constexpr auto kSparkBrightness{utl::make_array<uint8_t>(255u, 255u, 160u, 80u, 30u)};
constexpr uint8_t kLargestRadius{static_cast<uint8_t>(kSparkBrightness.size())};
/* From this radius on every other pixel of the ring is left out, so that it breaks up. */
constexpr uint8_t kFirstBrokenRadius{3u};

constexpr uint8_t Distance(uint8_t left, uint8_t right) {
  return static_cast<uint8_t>((left > right) ? (left - right) : (right - left));
}
}  // namespace

void Fireworks::Start() {
  launched_ = 0u;
  Launch(rockets_[0u], 0u);
  Launch(rockets_[1u], kSecondRocketDelay);
}

void Fireworks::Step() {
  Display::GetInstance().Clear();
  for (RocketType& rocket : rockets_) {
    StepRocket(rocket);
  }
}

void Fireworks::Launch(RocketType& rocket, uint8_t delay) {
  unsigned const column{(kMiddleOfColumns + (static_cast<unsigned>(launched_) * kColumnStep)) %
                        kNumberOfColumns};
  unsigned const height{static_cast<unsigned>(launched_) % kNumberOfApexRows};

  rocket.delay = delay;
  rocket.column = static_cast<uint8_t>(kFirstColumn + column);
  rocket.apex_row = static_cast<uint8_t>(kHighestApexRow + height);
  rocket.row = kBottomRow;
  rocket.radius = 0u;
  launched_++;
}

void Fireworks::StepRocket(RocketType& rocket) {
  if (rocket.delay > 0u) {
    rocket.delay--;
    return;
  }

  if (rocket.radius > 0u) {
    DrawSparks(rocket);
    if (rocket.radius == kLargestRadius) {
      Launch(rocket, 0u);
    } else {
      rocket.radius++;
    }
    return;
  }

  // On the grid, by the columns and the rows it is launched with: the write cannot fail.
  static_cast<void>(Display::GetInstance().SetPixel(rocket.column, rocket.row));
  if (rocket.row == rocket.apex_row) {
    rocket.radius = 1u;
  } else {
    rocket.row--;
  }
}

/*
 * In a colour of their own, though it is the display's: a step of the colour cycle or a change of
 * the brightness would otherwise write the faded sparks anew at full.
 */
void Fireworks::DrawSparks(RocketType const& rocket) {
  Pixel const color{Display::GetInstance().GetColorToShow()};
  uint8_t const brightness{kSparkBrightness[rocket.radius - 1u]};

  for (uint8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (IsSpark(rocket, column, row)) {
        // On the grid, as the loops walk it.
        static_cast<void>(Display::GetInstance().SetPixelInColor(column, row, color, brightness));
      }
    }
  }
}

/*
 * A pixel is on the ring if its distance rounds to the radius. In whole numbers, without a root:
 * from radius - 1/2 to radius + 1/2 is, squared, above radius * (radius - 1) and up to
 * radius * (radius + 1).
 */
bool Fireworks::IsSpark(RocketType const& rocket, uint8_t column, uint8_t row) {
  unsigned const columns{Distance(column, rocket.column)};
  unsigned const rows{Distance(row, rocket.apex_row)};
  unsigned const distance_squared{(columns * columns) + (rows * rows)};
  unsigned const radius{rocket.radius};
  bool const is_on_ring{(distance_squared > (radius * (radius - 1u))) &&
                        (distance_squared <= (radius * (radius + 1u)))};
  bool const is_left_out{(radius >= kFirstBrokenRadius) && (((columns + rows) % 2u) != 0u)};

  return is_on_ring && !is_left_out;
}
