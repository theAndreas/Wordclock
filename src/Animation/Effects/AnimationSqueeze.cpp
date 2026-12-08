// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the squeeze animation.
 */

#include "AnimationSqueeze.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"

void AnimationSqueeze::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationSqueeze::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    direction_ = static_cast<DirectionType>(SelectByTime(hour, minute, kNumberOfDirections));
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationSqueeze::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
    if (Display::GetInstance().IsCleared()) {
      SetMaxWordLength();
      state_ = StateType::kSetTime;
    }
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
    if (current_length_ > max_word_length_) {
      FinishWithClockWords(clock_words_table_);
    }
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationSqueeze::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  max_word_length_ = 0u;
  current_length_ = 1u;
  direction_ = DirectionType::kFromLeft;
}

void AnimationSqueeze::ClearTimeTask() {
  /*
   * Row by row, not over the linear pixel index: on the index a block at the end of
   * one row and a block at the start of the next count as one, which makes the
   * result depend on where the rows wrap.
   */
  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    ClearRow(static_cast<uint8_t>(row));
  }
}

void AnimationSqueeze::ClearRow(uint8_t row) {
  // Takes one letter off every block of the row, on the side the direction says, so
  // all words of the row get shorter at the same time.
  if (direction_ == DirectionType::kFromLeft) {
    ClearFirstLetterOfEveryBlock(row);
  } else {
    ClearLastLetterOfEveryBlock(row);
  }
}

void AnimationSqueeze::ClearFirstLetterOfEveryBlock(uint8_t row) {
  for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    if (Display::GetInstance().GetPixel(static_cast<uint8_t>(column), row)) {
      Display::GetInstance().ClearPixel(static_cast<uint8_t>(column), row);

      /* skip the rest of this block, only its first letter goes this frame */
      while (((column + 1u) < DISPLAY_NUMBER_OF_COLUMNS) &&
             Display::GetInstance().GetPixel(static_cast<uint8_t>(column + 1u), row)) {
        column++;
      }
    }
  }
}

void AnimationSqueeze::ClearLastLetterOfEveryBlock(uint8_t row) {
  for (int8_t column{DISPLAY_NUMBER_OF_COLUMNS - 1}; column >= 0; column--) {
    if (Display::GetInstance().GetPixel(static_cast<uint8_t>(column), row)) {
      Display::GetInstance().ClearPixel(static_cast<uint8_t>(column), row);

      while (((column - 1) >= 0) &&
             Display::GetInstance().GetPixel(static_cast<uint8_t>(column - 1), row)) {
        column--;
      }
    }
  }
}

void AnimationSqueeze::SetTimeTask() {
  Clock::SetTime(clock_words_table_, current_length_);
  current_length_++;
}

void AnimationSqueeze::SetMaxWordLength() {
  for (display_words::WordIdType const word_id : clock_words_table_) {
    uint8_t const current_word_length{display_words::GetDisplayWordLength(word_id)};
    if (current_word_length > max_word_length_) {
      max_word_length_ = current_word_length;
    }
  }
}
