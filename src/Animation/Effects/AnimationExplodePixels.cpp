// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the explode-pixels animation.
 */

#include "AnimationExplodePixels.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"

void AnimationExplodePixels::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationExplodePixels::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    Display::GetInstance().SetPixel(kColumnCenter, kRowCenter);
    shift_counter_ = 0u;
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationExplodePixels::Task() {
  if (state_ == StateType::kClearTime) {
    if (shift_counter_ < kShiftCounterMaxValue) {
      shift_counter_++;
      ClearTimeTask();
    } else {
      SetStateToSetTime();
    }
  }
  if (state_ == StateType::kSetTime) {
    if (shift_counter_ >= 2u) {
      shift_counter_--;
      SetTimeTask();
    } else {
      FinishWithClockWords(clock_words_table_);
    }
  }
}

void AnimationExplodePixels::Reset() {
  shift_counter_ = 0u;
  clock_words_table_.fill(display_words::WordIdType::kNone);
}

void AnimationExplodePixels::ClearTimeTask() {
  ShiftQuadrantUpperLeft();
  ShiftQuadrantLowerRight();
  ShiftQuadrantUpperRight();
  ShiftQuadrantLowerLeft();
}

void AnimationExplodePixels::SetTimeTask() {
  DisplayPixels pixels;
  Display::GetInstance().Clear();
  SetTime(pixels);
  ShiftQuadrants(pixels, shift_counter_);
  Display::GetInstance().SetPixel(kColumnCenter, kRowCenter);
}

void AnimationExplodePixels::SetStateToSetTime() {
  state_ = StateType::kSetTime;
  Display::GetInstance().Clear();
  shift_counter_ = kShiftCounterMaxValue;
}

void AnimationExplodePixels::ShiftQuadrants(DisplayPixels& pixels, uint8_t number_of_shifts) {
  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (pixels.GetPixel(static_cast<uint8_t>(column), static_cast<uint8_t>(row))) {
        SetNewPixel(static_cast<uint8_t>(column), static_cast<uint8_t>(row),
                    ShiftColumnTowardsCenter(static_cast<uint8_t>(column), number_of_shifts),
                    ShiftRowTowardsCenter(static_cast<uint8_t>(row), number_of_shifts));
      }
    }
  }
}

template <void (*Shift)(uint8_t column, uint8_t row)>
void AnimationExplodePixels::ShiftIfLit(uint8_t column, uint8_t row) {
  if (Display::GetInstance().GetPixel(column, row)) {
    Shift(column, row);
  }
}

void AnimationExplodePixels::ShiftQuadrantUpperLeft() {
  for (int8_t column{kColumnCenter}; column >= 0; column--) {
    for (int8_t row{kRowCenter}; row >= 0; row--) {
      ShiftIfLit<ShiftDownRight>(ToCoordinate(column), ToCoordinate(row));
    }
  }
}

void AnimationExplodePixels::ShiftDownRight(uint8_t column, uint8_t row) {
  uint8_t column_next{column};
  uint8_t row_next{row};

  if (column < kColumnCenter) {
    column_next++;
  }
  if (row < kRowCenter) {
    row_next++;
  }
  ClearOldAndSetNewPixel(column, row, column_next, row_next);
}

void AnimationExplodePixels::ShiftQuadrantUpperRight() {
  for (uint_fast8_t column{kColumnCenter + 1u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    for (int8_t row{kRowCenter - 1u}; row >= 0; row--) {
      ShiftIfLit<ShiftDownLeft>(static_cast<uint8_t>(column), ToCoordinate(row));
    }
  }
}

void AnimationExplodePixels::ShiftDownLeft(uint8_t column, uint8_t row) {
  uint8_t column_next{column};
  uint8_t row_next{row};

  if (column > kColumnCenter) {
    column_next--;
  }
  if (row < kRowCenter) {
    row_next++;
  }
  ClearOldAndSetNewPixel(column, row, column_next, row_next);
}

void AnimationExplodePixels::ShiftQuadrantLowerLeft() {
  for (int8_t column{kColumnCenter - 1u}; column >= 0; column--) {
    for (int8_t row{kRowCenter + 1u}; row < static_cast<int8_t>(DISPLAY_NUMBER_OF_ROWS); row++) {
      ShiftIfLit<ShiftUpRight>(ToCoordinate(column), ToCoordinate(row));
    }
  }
}

void AnimationExplodePixels::ShiftUpRight(uint8_t column, uint8_t row) {
  uint8_t column_next{column};
  uint8_t row_next{row};

  if (column < kColumnCenter) {
    column_next++;
  }
  if (row > kRowCenter) {
    row_next--;
  }
  ClearOldAndSetNewPixel(column, row, column_next, row_next);
}

void AnimationExplodePixels::ShiftQuadrantLowerRight() {
  for (uint_fast8_t column{kColumnCenter}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    for (int8_t row{kRowCenter}; row < static_cast<int8_t>(DISPLAY_NUMBER_OF_ROWS); row++) {
      ShiftIfLit<ShiftUpLeft>(static_cast<uint8_t>(column), ToCoordinate(row));
    }
  }
}

void AnimationExplodePixels::ShiftUpLeft(uint8_t column, uint8_t row) {
  uint8_t column_next{column};
  uint8_t row_next{row};

  if (column > kColumnCenter) {
    column_next--;
  }
  if (row > kRowCenter) {
    row_next--;
  }
  ClearOldAndSetNewPixel(column, row, column_next, row_next);
}

void AnimationExplodePixels::ClearOldAndSetNewPixel(uint8_t column_old, uint8_t row_old,
                                                    uint8_t column_new, uint8_t row_new) {
  if ((column_old != column_new) || (row_old != row_new)) {
    Display::GetInstance().ClearPixel(column_old, row_old);
    Display::GetInstance().SetPixel(column_new, row_new);
  }
}

void AnimationExplodePixels::SetNewPixel(uint8_t column_old, uint8_t row_old, uint8_t column_new,
                                         uint8_t row_new) {
  if ((column_old != column_new) || (row_old != row_new)) {
    Display::GetInstance().SetPixel(column_new, row_new);
  }
}
