// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the drop animation.
 */

#include "AnimationDrop.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"
#include "DisplayWord.h"

void AnimationDrop::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationDrop::SetTime(byte hour, byte minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    SetNextWordIndex();
    if (!SetNextActivePixelIndex()) {
      SetStateToSetTime();
    } else {
      state_ = StateType::kClearTime;
    }
  }
  return return_value;
}

void AnimationDrop::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationDrop::Reset() {
  row_ = 0u;
  column_ = 0u;
  clock_words_table_.fill(display_words::WordIdType::kNone);
  current_word_index_ = static_cast<byte>(clock_words_table_.size() - 1u);
}

void AnimationDrop::ClearTimeTask() {
  // toggle current Pixel
  if (row_ < DISPLAY_NUMBER_OF_ROWS && column_ < DISPLAY_NUMBER_OF_COLUMNS) {
    Display::GetInstance().TogglePixel(column_, row_);
  }
  // increment row and check for out of bounds
  if (row_ + 1u < DISPLAY_NUMBER_OF_ROWS) {
    // toggle Pixel in next row
    row_++;
    Display::GetInstance().TogglePixel(column_, row_);
  } else {
    // no more active pixels available
    if (!SetNextActivePixelIndex()) {
      SetStateToSetTime();
    }
  }
}

void AnimationDrop::SetTimeTask() {
  DisplayWord current_word = display_words::GetDisplayWord(clock_words_table_[current_word_index_]);
  byte const max_column = static_cast<byte>(
      display_words::GetDisplayWordColumn(clock_words_table_[current_word_index_]) +
      current_word.GetLength() - 1u);

  if (SetNextRow(current_word.GetRow())) {
    Display::GetInstance().ClearPixel(column_, static_cast<byte>(row_ - 1u));
  } else {
    if (!SetNextColumn(max_column)) {
      FinishWithClockWords(clock_words_table_);
      Reset();
      return;
    }
  }
  Display::GetInstance().SetPixel(column_, row_);
}

bool AnimationDrop::SetNextActivePixelIndex() {
  for (int16_t index = DISPLAY_NUMBER_OF_PIXELS - 1u; index >= 0; index--) {
    Display::IndexType const pixel_index = static_cast<Display::IndexType>(index);
    if (Display::GetInstance().GetPixel(pixel_index)) {
      Display::GetInstance().IndexToColumnAndRow(pixel_index, column_, row_);
      return true;
    }
  }
  return false;
}

bool AnimationDrop::SetNextWordIndex() {
  /*
   * int rather than int8_t: the loop has to be able to go below zero to end, and
   * initialising a signed byte from the unsigned expression on the right got there by
   * an implementation-defined conversion rather than by arithmetic.
   */
  for (int index = static_cast<int>(current_word_index_) - 1; index >= 0; index--) {
    byte const word_index = static_cast<byte>(index);
    if (clock_words_table_[word_index] != display_words::WordIdType::kNone) {
      current_word_index_ = word_index;
      return true;
    }
  }
  return false;
}

void AnimationDrop::SetStateToSetTime() {
  row_ = 0u;
  column_ = display_words::GetDisplayWordColumn(clock_words_table_[current_word_index_]);
  Display::GetInstance().SetPixel(column_, row_);
  state_ = StateType::kSetTime;
}

bool AnimationDrop::SetNextRow(byte max_row) {
  if (row_ >= max_row) {
    return false;
  } else {
    row_++;
    return true;
  }
}

bool AnimationDrop::SetNextColumn(byte max_column) {
  if (column_ >= max_column) {
    if (SetNextWordIndex()) {
      column_ = display_words::GetDisplayWordColumn(clock_words_table_[current_word_index_]);
      row_ = 0u;
      return true;
    } else {
      return false;
    }
  } else {
    column_++;
    row_ = 0u;
    return true;
  }
}
