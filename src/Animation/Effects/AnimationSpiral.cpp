// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the spiral animation.
 */

#include "AnimationSpiral.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"
#include "utl/min_max.h"

namespace {

/*
 * A ring is two pixels narrower and lower than the one around it, so a grid whose shorter side
 * is even ends on a ring at least two pixels wide, and every ring has four sides. A shorter side
 * that is odd would end on a ring one pixel wide, a row or a column alone, which ToRingPixel()
 * does not walk.
 */
static_assert((utl::Min(DISPLAY_NUMBER_OF_COLUMNS, DISPLAY_NUMBER_OF_ROWS) % 2u) == 0u,
              "AnimationSpiral: the shorter side of the grid must be even");

// The pixels of the outermost ring, the edge of the display.
constexpr uint8_t kEdgePixels{(2u * (DISPLAY_NUMBER_OF_COLUMNS + DISPLAY_NUMBER_OF_ROWS)) - 4u};
// How many pixels fewer each ring has than the one around it: two on each of its four sides.
constexpr uint8_t kPixelsLessPerRing{8u};

}  // namespace

void AnimationSpiral::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationSpiral::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    trail_.Reset();
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationSpiral::Task() {
  if ((state_ == StateType::kSetTime) &&
      !trail_.Step(clock_words_table_, &ToSpiral, ANIMATION_SPIRAL_LENGTH)) {
    FinishWithClockWords(clock_words_table_);
  }
}

Display::IndexType AnimationSpiral::ToSpiral(uint8_t position) {
  if (position >= DISPLAY_NUMBER_OF_LEDS) {
    return DISPLAY_NUMBER_OF_LEDS;
  }

  // The rings before the one the position lies on, each eight pixels shorter than the last.
  uint8_t ring{0u};
  uint8_t ring_pixels{kEdgePixels};
  while (position >= ring_pixels) {
    position = static_cast<uint8_t>(position - ring_pixels);
    ring_pixels = static_cast<uint8_t>(ring_pixels - kPixelsLessPerRing);
    ring++;
  }
  return ToRingPixel(ring, position);
}

// The pixel at position on the ring, clockwise from its top left corner: along its top side, down
// its right one, back along its bottom one and up its left one.
Display::IndexType AnimationSpiral::ToRingPixel(uint8_t ring, uint8_t position) {
  auto const width{static_cast<uint8_t>(DISPLAY_NUMBER_OF_COLUMNS - (2u * ring))};
  auto const height{static_cast<uint8_t>(DISPLAY_NUMBER_OF_ROWS - (2u * ring))};
  auto const right{static_cast<uint8_t>(ring + width - 1u)};
  auto const bottom{static_cast<uint8_t>(ring + height - 1u)};
  auto const top_end{width};
  auto const right_end{static_cast<uint8_t>(top_end + height - 1u)};
  auto const bottom_end{static_cast<uint8_t>(right_end + width - 1u)};

  uint8_t column{ring};
  uint8_t row{ring};
  if (position < top_end) {
    column = static_cast<uint8_t>(ring + position);
  } else if (position < right_end) {
    column = right;
    row = static_cast<uint8_t>(ring + 1u + (position - top_end));
  } else if (position < bottom_end) {
    column = static_cast<uint8_t>(right - 1u - (position - right_end));
    row = bottom;
  } else {
    row = static_cast<uint8_t>(bottom - 1u - (position - bottom_end));
  }
  return Display::ColumnAndRowToIndex(column, row);
}

void AnimationSpiral::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  trail_.Reset();
}
