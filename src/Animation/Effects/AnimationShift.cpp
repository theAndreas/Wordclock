// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the shift animation.
 */

#include "AnimationShift.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"
#include "Transformation/transformation.h"

void AnimationShift::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationShift::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationShift::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationShift::Reset() {
#if ANIMATION_SHIFT_HORIZONTAL
  current_column_ = 0u;
#endif

#if ANIMATION_SHIFT_VERTICAL
  current_row_ = 0u;
#endif
  clock_words_table_.fill(display_words::WordIdType::kNone);
}

void AnimationShift::ClearTimeTask() {
#if ANIMATION_SHIFT_HORIZONTAL
  if (current_column_ < DISPLAY_NUMBER_OF_COLUMNS) {
    transformation::ShiftRight();
    current_column_++;
  } else {
    state_ = StateType::kSetTime;
    current_column_ = 0u;
  }
#endif

#if ANIMATION_SHIFT_VERTICAL
  if (current_row_ < DISPLAY_NUMBER_OF_ROWS) {
    transformation::ShiftDown();
    current_row_++;
  } else {
    state_ = StateType::kSetTime;
    current_row_ = 0u;
  }
#endif
}

void AnimationShift::SetTimeTask() {
#if ANIMATION_SHIFT_HORIZONTAL
  if (current_column_ < DISPLAY_NUMBER_OF_COLUMNS) {
    transformation::ShiftRight();
    for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
      if (IsPixelPartOfClockWords(clock_words_table_,
                                  DISPLAY_NUMBER_OF_COLUMNS - current_column_ - 1u,
                                  static_cast<uint8_t>(row))) {
        Display::GetInstance().SetPixel(0u, static_cast<uint8_t>(row));
      }
    }
    current_column_++;
  } else {
    FinishWithClockWords(clock_words_table_);
  }
#endif

#if ANIMATION_SHIFT_VERTICAL
  if (current_row_ < DISPLAY_NUMBER_OF_ROWS) {
    transformation::ShiftDown();
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (IsPixelPartOfClockWords(clock_words_table_, column,
                                  DISPLAY_NUMBER_OF_ROWS - current_row_ - 1u)) {
        Display::GetInstance().SetPixel(column, 0u);
      }
    }
    current_row_++;
  } else {
    FinishWithClockWords(clock_words_table_);
  }
#endif
}
