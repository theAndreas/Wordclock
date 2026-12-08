// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the wipe animation.
 */

#include "AnimationWipe.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"

void AnimationWipe::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationWipe::SetTime(byte hour, byte minute) {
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

void AnimationWipe::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationWipe::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  index_ = 0u;
  set_pixel_state_ = SetPixelStateType::kDown;
}

void AnimationWipe::ClearTimeTask() {
  byte column{Display::IndexToColumn(index_)};
  byte row{Display::IndexToRow(index_)};

  for (bool on_grid{true}; on_grid; on_grid = StepDownLeft(column, row)) {
    if (Display::GetInstance().GetPixel(column, row)) {
      if (set_pixel_state_ == SetPixelStateType::kDown) {
        SetPixelDown(column, row);
      } else {
        SetPixelRight(column, row);
      }
    }
  }

  if (set_pixel_state_ == SetPixelStateType::kDown) {
    set_pixel_state_ = SetPixelStateType::kRight;
  } else {
    set_pixel_state_ = SetPixelStateType::kDown;
  }

  if (!SetNextIndex()) {
    index_ = 0u;
    state_ = StateType::kSetTime;
  }
}

void AnimationWipe::SetTimeTask() {
  byte column{Display::IndexToColumn(index_)};
  byte row{Display::IndexToRow(index_)};

  for (bool on_grid{true}; on_grid; on_grid = StepDownLeft(column, row)) {
    if (IsPixelPartOfClockWords(clock_words_table_, column, row)) {
      Display::GetInstance().SetPixel(column, row);
    }
  }

  if (!SetNextIndex()) {
    FinishWithClockWords(clock_words_table_);
  }
}

// One pixel further down to the left along a diagonal; false once that leaves the grid.
bool AnimationWipe::StepDownLeft(byte& column, byte& row) {
  return (column-- != 0u) && (row++ < (DISPLAY_NUMBER_OF_ROWS - 1u));
}

bool AnimationWipe::SetNextIndex() {
  bool return_value{true};
  byte column{Display::IndexToColumn(index_)};
  byte row{Display::IndexToRow(index_)};

  if (column < (DISPLAY_NUMBER_OF_COLUMNS - 1u)) {
    column++;
  } else if (row < (DISPLAY_NUMBER_OF_ROWS - 1u)) {
    row++;
  } else {
    return_value = false;
  }

  index_ = Display::ColumnAndRowToIndex(column, row);
  return return_value;
}

void AnimationWipe::SetPixelDown(byte column, byte row) {
  Display::GetInstance().ClearPixel(column, row);

  for (uint_fast8_t row_next{static_cast<uint_fast8_t>(row + 1u)};
       row_next < DISPLAY_NUMBER_OF_ROWS; row_next++) {
    if (!Display::GetInstance().GetPixel(column, static_cast<byte>(row_next))) {
      Display::GetInstance().SetPixel(column, static_cast<byte>(row_next));
      break;
    }
  }
}

void AnimationWipe::SetPixelRight(byte column, byte row) {
  Display::GetInstance().ClearPixel(column, row);

  for (uint_fast8_t column_next{static_cast<uint_fast8_t>(column + 1u)};
       column_next < DISPLAY_NUMBER_OF_COLUMNS; column_next++) {
    if (!Display::GetInstance().GetPixel(static_cast<byte>(column_next), row)) {
      Display::GetInstance().SetPixel(static_cast<byte>(column_next), row);
      break;
    }
  }
}
