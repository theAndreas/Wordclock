// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the cube animation.
 */

#include "AnimationCube.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"

void AnimationCube::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationCube::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    SetMaxBorder();
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationCube::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationCube::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  SetMinBorder();
}

void AnimationCube::SetStateToSetTime() {
  ClearBorderPixels();
  state_ = StateType::kSetTime;
  SetMinBorder();
}

void AnimationCube::ClearTimeTask() {
  switch (border_state_) {
    case BorderStateType::kMax:
      SetBorderPixels();
      border_state_ = BorderStateType::kBetween;
      break;
    case BorderStateType::kBetween:
      ClearBorderPixels();
      if (!DecreaseBorder()) {
        SetStateToSetTime();
      } else {
        SetBorderPixels();
      }
      break;
    default:
      break;
  }
}

void AnimationCube::SetTimeTask() {
  switch (border_state_) {
    case BorderStateType::kMin:
      SetBorderPixels();
      border_state_ = BorderStateType::kBetween;
      break;
    case BorderStateType::kBetween:
      ClearBorderPixelsWithoutClockPixels();
      if (!IncreaseBorder()) {
        FinishWithClockWords(clock_words_table_);
      } else {
        SetBorderPixels();
      }
      break;
    default:
      break;
  }
}

void AnimationCube::ClearBorderPixelsWithoutClockPixels() {
  for (uint_fast8_t column{border_.column_start}; column <= border_.column_end; column++) {
    if (!IsPixelPartOfClockWords(clock_words_table_, static_cast<uint8_t>(column),
                                 border_.row_start)) {
      // clear border top
      Display::GetInstance().ClearPixel(static_cast<uint8_t>(column), border_.row_start);
    }
    if (!IsPixelPartOfClockWords(clock_words_table_, static_cast<uint8_t>(column),
                                 border_.row_end)) {
      // clear border bottom
      Display::GetInstance().ClearPixel(static_cast<uint8_t>(column), border_.row_end);
    }
  }
  for (uint_fast8_t row{border_.row_start}; row <= border_.row_end; row++) {
    if (!IsPixelPartOfClockWords(clock_words_table_, border_.column_start,
                                 static_cast<uint8_t>(row))) {
      // clear border left
      Display::GetInstance().ClearPixel(border_.column_start, static_cast<uint8_t>(row));
    }
    if (!IsPixelPartOfClockWords(clock_words_table_, border_.column_end,
                                 static_cast<uint8_t>(row))) {
      // clear border right
      Display::GetInstance().ClearPixel(border_.column_end, static_cast<uint8_t>(row));
    }
  }
}

void AnimationCube::WriteBorderPixels(bool value) const {
  for (uint_fast8_t column{border_.column_start}; column <= border_.column_end; column++) {
    // set border top
    Display::GetInstance().WritePixel(static_cast<uint8_t>(column), border_.row_start, value);
    // set border bottom
    Display::GetInstance().WritePixel(static_cast<uint8_t>(column), border_.row_end, value);
  }
  for (uint_fast8_t row{border_.row_start}; row <= border_.row_end; row++) {
    // set border left
    Display::GetInstance().WritePixel(border_.column_start, static_cast<uint8_t>(row), value);
    // set border right
    Display::GetInstance().WritePixel(border_.column_end, static_cast<uint8_t>(row), value);
  }
}

bool AnimationCube::IncreaseBorder() {
  bool return_value{true};

  if (border_.column_start > 0u) {
    border_.column_start--;
  } else {
    return_value = false;
  }
  if (border_.column_end < (DISPLAY_NUMBER_OF_COLUMNS - 1)) {
    border_.column_end++;
  } else {
    return_value = false;
  }
  if (border_.row_start > 0u) {
    border_.row_start--;
  } else {
    return_value = false;
  }
  if (border_.row_end < (DISPLAY_NUMBER_OF_ROWS - 1)) {
    border_.row_end++;
  } else {
    return_value = false;
  }

  return return_value;
}

bool AnimationCube::DecreaseBorder() {
  bool return_value{true};

  if (border_.column_start < ANIMATION_CUBE_COLUMN_START_MAX_VALUE) {
    border_.column_start++;
  } else {
    return_value = false;
  }
  if (border_.column_end > ANIMATION_CUBE_COLUMN_END_MIN_VALUE) {
    border_.column_end--;
  } else {
    return_value = false;
  }
  if (border_.row_start < ANIMATION_CUBE_ROW_START_MAX_VALUE) {
    border_.row_start++;
  } else {
    return_value = false;
  }
  if (border_.row_end > ANIMATION_CUBE_ROW_END_MIN_VALUE) {
    border_.row_end--;
  } else {
    return_value = false;
  }

  return return_value;
}

void AnimationCube::SetMaxBorder() {
  border_.column_start = 0u;
  border_.column_end = DISPLAY_NUMBER_OF_COLUMNS - 1u;
  border_.row_start = 0u;
  border_.row_end = DISPLAY_NUMBER_OF_ROWS - 1u;
  border_state_ = BorderStateType::kMax;
}

void AnimationCube::SetMinBorder() {
  border_.column_start = ANIMATION_CUBE_COLUMN_START_MAX_VALUE;
  border_.column_end = ANIMATION_CUBE_COLUMN_END_MIN_VALUE;
  border_.row_start = ANIMATION_CUBE_ROW_START_MAX_VALUE;
  border_.row_end = ANIMATION_CUBE_ROW_END_MIN_VALUE;
  border_state_ = BorderStateType::kMin;
}
