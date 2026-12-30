// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the radar animation.
 */

#include "AnimationRadar.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"

// A pixel right in the centre would have no direction, and ToShareOfQuarter() would divide by 0.
static_assert(((DISPLAY_NUMBER_OF_COLUMNS % 2u) == 0u) || ((DISPLAY_NUMBER_OF_ROWS % 2u) == 0u),
              "AnimationRadar: the columns or the rows of the grid must be even in number");

void AnimationRadar::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationRadar::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    step_ = 0u;
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationRadar::Task() {
  if (state_ == StateType::kSetTime) {
    SetTimeTask();
  }
}

void AnimationRadar::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  step_ = 0u;
}

void AnimationRadar::SetTimeTask() {
  if (step_ >= kSteps) {
    FinishWithClockWords(clock_words_table_);
    return;
  }

  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      DrawPixel(static_cast<uint8_t>(column), static_cast<uint8_t>(row));
    }
  }
  step_++;
}

void AnimationRadar::DrawPixel(uint8_t column, uint8_t row) const {
  uint_fast8_t const direction{ToDirection(column, row)};
  if (step_ < direction) {
    // The beam has not come by yet: the previous time stays.
    return;
  }

  // On the grid, as the caller walks it: no write can fail.
  Display& display{Display::GetInstance()};
  auto const age{static_cast<uint_fast8_t>(step_ - direction)};
  if ((age < kBeamWidth) || IsPixelPartOfClockWords(clock_words_table_, column, row)) {
    static_cast<void>(display.SetPixel(column, row));
  } else if (age < (kBeamWidth + kTrailLength)) {
    auto const steps_left{static_cast<uint_fast8_t>((kBeamWidth + kTrailLength) - age)};
    static_cast<void>(
        display.SetPixel(column, row, static_cast<uint8_t>(steps_left * kTrailBrightnessStep)));
  } else {
    static_cast<void>(display.ClearPixel(column, row));
  }
}

uint8_t AnimationRadar::ToDirection(uint8_t column, uint8_t row) {
  /*
   * The angle clockwise from the top, without an arc tangent or a table: the quarter the pixel
   * lies in, and how far through it. Each quarter starts on one axis, where nothing of it is
   * covered, and ends on the next, where nothing is left.
   */
  CentreOffsetType const offset{ToCentreOffset(column, row)};
  bool const is_right{offset.columns >= 0};
  bool const is_above{offset.rows < 0};
  auto const across{static_cast<uint8_t>(is_right ? offset.columns : -offset.columns)};
  auto const along{static_cast<uint8_t>(is_above ? -offset.rows : offset.rows)};

  uint_fast8_t quarter{0u};
  if (is_right) {
    quarter = is_above ? 0u : 1u;
  } else {
    quarter = is_above ? 3u : 2u;
  }
  bool const starts_upright{(quarter % 2u) == 0u};
  QuarterType const place{starts_upright ? QuarterType{across, along} : QuarterType{along, across}};
  return static_cast<uint8_t>((quarter * kDirectionsPerQuarter) + ToShareOfQuarter(place));
}

/*
 * The share of the two offsets' sum rather than of the angle: it grows with the angle all the
 * same, so the beam meets the pixels in the right order, and differs from it by too little to see.
 */
uint8_t AnimationRadar::ToShareOfQuarter(QuarterType quarter) {
  auto const whole{static_cast<unsigned>(quarter.covered + quarter.left)};
  return static_cast<uint8_t>((static_cast<unsigned>(quarter.covered) * kDirectionsPerQuarter) /
                              whole);
}
