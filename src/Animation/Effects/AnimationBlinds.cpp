// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the blinds animation.
 */

#include "AnimationBlinds.h"

#include "Display.h"
#include "Display/display_words.h"
#include "Transformation/transformation.h"

void AnimationBlinds::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationBlinds::SetTime(uint8_t hour, uint8_t minute) {
  utl::Status const return_value{TakeTime(hour, minute, clock_words_table_)};
  if (return_value.IsOk()) {
    step_ = 0u;
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationBlinds::Task() {
  if (state_ == StateType::kSetTime) {
    SetTimeTask();
  }
}

void AnimationBlinds::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  step_ = 0u;
}

void AnimationBlinds::SetTimeTask() {
  if (step_ < DISPLAY_NUMBER_OF_COLUMNS) {
    for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
      SlideRow(static_cast<uint8_t>(row));
    }
    step_++;
  } else {
    FinishWithClockWords(clock_words_table_);
  }
}

void AnimationBlinds::SlideRow(uint8_t row) const {
  /*
   * The pixel that comes in first ends up furthest from the end it comes in at: a row that slides
   * to the left takes the new time from its first column on, one to the right from its last.
   */
  constexpr uint8_t kLastColumn{DISPLAY_NUMBER_OF_COLUMNS - 1u};
  bool const is_to_left{(row % 2u) == 0u};
  auto const mirrored{static_cast<uint8_t>(kLastColumn - step_)};
  uint8_t const source{is_to_left ? step_ : mirrored};
  uint8_t const target{is_to_left ? kLastColumn : uint8_t{0u}};

  // The row lies on the grid, as the caller walks it: neither the shift nor the pixel can fail.
  static_cast<void>(is_to_left ? transformation::ShiftRowLeft(row)
                               : transformation::ShiftRowRight(row));
  bool const is_lit{IsPixelPartOfClockWords(clock_words_table_, source, row)};
  static_cast<void>(Display::GetInstance().WritePixel(target, row, is_lit));
}
