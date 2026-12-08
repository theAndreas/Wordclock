// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the roll animation.
 */

#include "AnimationRoll.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"
#include "Transformation/transformation.h"

void AnimationRoll::Init() {
  Animation::Init(StateType::kIdle);
  /* a run in ModeType::kFixed starts from here without the animation being made anew */
  Reset();
}

utl::Status AnimationRoll::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    direction_ = CalcDirection(hour, minute);
    step_ = 0u;
    // no clear phase: the previous time is still on the display and rolls out
    // while the new one rolls in behind it
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationRoll::Task() {
  if (state_ == StateType::kSetTime) {
    SetTimeTask();
  }
}

void AnimationRoll::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  step_ = 0u;
  direction_ = DirectionType::kRight;
}

void AnimationRoll::SetTimeTask() {
  if (step_ < NumberOfSteps()) {
    if ((direction_ == DirectionType::kRight) || (direction_ == DirectionType::kLeft)) {
      RollHorizontal();
    } else {
      RollVertical();
    }
    step_++;
  } else {
    /* the new time has reached its place, nothing left to shift */
    FinishWithClockWords(clock_words_table_);
    Reset();
  }
}

void AnimationRoll::RollHorizontal() {
  /*
   * Shift everything by one and feed the column of the new time that belongs in at
   * the freed edge. The remaining shifts carry it to its final column, so the
   * column entering in step n is the one that ends up n columns away from the edge
   * it entered at.
   */
  if (direction_ == DirectionType::kRight) {
    transformation::ShiftRight();
    for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
      if (IsPixelPartOfClockWords(clock_words_table_, DISPLAY_NUMBER_OF_COLUMNS - step_ - 1u,
                                  static_cast<uint8_t>(row))) {
        Display::GetInstance().SetPixel(0u, static_cast<uint8_t>(row));
      }
    }
  } else {
    transformation::ShiftLeft();
    for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
      if (IsPixelPartOfClockWords(clock_words_table_, step_, static_cast<uint8_t>(row))) {
        Display::GetInstance().SetPixel(DISPLAY_NUMBER_OF_COLUMNS - 1u, static_cast<uint8_t>(row));
      }
    }
  }
}

void AnimationRoll::RollVertical() {
  /* same as RollHorizontal(), with rows instead of columns */
  if (direction_ == DirectionType::kDown) {
    transformation::ShiftDown();
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (IsPixelPartOfClockWords(clock_words_table_, static_cast<uint8_t>(column),
                                  DISPLAY_NUMBER_OF_ROWS - step_ - 1u)) {
        Display::GetInstance().SetPixel(static_cast<uint8_t>(column), 0u);
      }
    }
  } else {
    transformation::ShiftUp();
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (IsPixelPartOfClockWords(clock_words_table_, static_cast<uint8_t>(column), step_)) {
        Display::GetInstance().SetPixel(static_cast<uint8_t>(column), DISPLAY_NUMBER_OF_ROWS - 1u);
      }
    }
  }
}

uint8_t AnimationRoll::NumberOfSteps() const {
  if ((direction_ == DirectionType::kRight) || (direction_ == DirectionType::kLeft)) {
    return DISPLAY_NUMBER_OF_COLUMNS;
  }

  return DISPLAY_NUMBER_OF_ROWS;
}

AnimationRoll::DirectionType AnimationRoll::CalcDirection(uint8_t hour, uint8_t minute) {
  return static_cast<DirectionType>(SelectByTime(hour, minute, kNumberOfDirections));
}
