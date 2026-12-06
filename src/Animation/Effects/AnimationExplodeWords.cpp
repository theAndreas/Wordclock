// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the explode-words animation.
 */

#include "AnimationExplodeWords.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"

void AnimationExplodeWords::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationExplodeWords::SetTime(byte hour, byte minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    if (SetNextWordToClear()) {
      state_ = StateType::kClearTime;
    } else {
      StartSetTime();
    }
  }
  return return_value;
}

void AnimationExplodeWords::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationExplodeWords::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  clock_words_table_index_ = 0u;
  current_word_index_ = Display::GetInstance().ColumnAndRowToIndex(0u, kRowCenter);
  current_word_length_ = 0u;
  current_column_ = 0u;
  current_row_ = 0u;
}

void AnimationExplodeWords::ClearTimeTask() {
  if (!ShiftWord(GetClearFinalColumn(), GetClearFinalRow())) {
    ToggleWordOnDisplay();
    if (!SetNextWordToClear()) {
      StartSetTime();
    }
  }
}

/*
 * The second half begins with the first word of the list that is one: with "es ist" left
 * out, the first place is empty. A display that was dark when the run started goes straight
 * here, and used to start on a word of no length that travelled for nothing.
 */
void AnimationExplodeWords::StartSetTime() {
  state_ = StateType::kSetTime;
  clock_words_table_index_ = 0u;

  if (clock_words_table_[clock_words_table_index_] != display_words::WordIdType::kNone) {
    SetWordToSet(clock_words_table_[clock_words_table_index_]);
  } else if (!SetNextWordToSet()) {
    FinishWithClockWords(clock_words_table_);
    return;
  } else {
    // SetNextWordToSet() found a word further down the list and took it.
  }
  SetWordOnDisplay();
}

void AnimationExplodeWords::SetTimeTask() {
  if (!ShiftWord(GetSetFinalColumn(), GetSetFinalRow())) {
    if (!SetNextWordToSet()) {
      FinishWithClockWords(clock_words_table_);
    } else {
      ToggleWordOnDisplay();
    }
  }
}

bool AnimationExplodeWords::ShiftWord(byte final_colum, byte final_row) {
  if (current_column_ != GetNextColumn(final_colum) || current_row_ != GetNextRow(final_row)) {
    ToggleWordOnDisplay();
    current_column_ = GetNextColumn(final_colum);
    current_row_ = GetNextRow(final_row);
    ToggleWordOnDisplay();
    return true;
  } else {
    return false;
  }
}

void AnimationExplodeWords::ToggleWordOnDisplay() const {
  for (uint_fast8_t column_index{current_column_};
       column_index < current_column_ + current_word_length_; column_index++) {
    Display::GetInstance().TogglePixel(static_cast<byte>(column_index), current_row_);
  }
}

void AnimationExplodeWords::SetWordOnDisplay() const {
  for (uint_fast8_t column_index{current_column_};
       column_index < current_column_ + current_word_length_; column_index++) {
    Display::GetInstance().SetPixel(static_cast<byte>(column_index), current_row_);
  }
}

bool AnimationExplodeWords::SetNextWordToClear() {
  current_column_ =
      Display::GetInstance().IndexToColumn(current_word_index_) + current_word_length_;
  current_row_ = Display::GetInstance().IndexToRow(current_word_index_);

  do {
    if (SetNextWordToClearInColumn()) {
      return true;
    }
    current_column_ = 0;
  } while (SetNextRowToClear());

  return false;
}

bool AnimationExplodeWords::SetNextWordToClearInColumn() {
  for (; current_column_ < DISPLAY_NUMBER_OF_COLUMNS; current_column_++) {
    if (Display::GetInstance().GetPixel(current_column_, current_row_)) {
      current_word_index_ =
          Display::GetInstance().ColumnAndRowToIndex(current_column_, current_row_);
      SetWordLength();
      return true;
    }
  }
  return false;
}

bool AnimationExplodeWords::SetNextRowToClear() {
  if (current_row_ > 0 && current_row_ < DISPLAY_NUMBER_OF_ROWS) {
    if (current_row_ >= kRowCenter) {
      current_row_ = DISPLAY_NUMBER_OF_ROWS - current_row_ - 1u;
    } else {
      current_row_ = DISPLAY_NUMBER_OF_ROWS - current_row_;
    }
    return true;
  } else {
    return false;
  }
}

bool AnimationExplodeWords::SetNextWordToSet() {
  for (uint_fast8_t index{static_cast<uint_fast8_t>(clock_words_table_index_ + 1u)};
       index < clock_words_table_.size(); index++) {
    if (clock_words_table_[index] != display_words::WordIdType::kNone) {
      clock_words_table_index_ = static_cast<byte>(index);
      SetWordToSet(clock_words_table_[clock_words_table_index_]);
      return true;
    }
  }
  return false;
}

void AnimationExplodeWords::SetWordToSet(display_words::WordIdType word_id) {
  SetWordIndex(word_id);
  current_word_length_ = display_words::GetDisplayWordLength(word_id);
  current_column_ = GetClearFinalColumn();
  current_row_ = GetClearFinalRow();
}

void AnimationExplodeWords::SetWordIndex(display_words::WordIdType word_id) {
  byte column = display_words::GetDisplayWordColumn(word_id);
  byte row = display_words::GetDisplayWordRow(word_id);
  current_word_index_ = Display::GetInstance().ColumnAndRowToIndex(column, row);
}

/*
 * The lit pixels from the word's first one to the end of its row, and no further. It used to
 * count on by index into the next row, so with every pixel lit the first word, from the start of
 * the centre row, was 55: its centre column, GetClearFinalColumn(), wrapped below 0 to 234 in a
 * byte, and once the word had travelled to column 201, ToggleWordOnDisplay() counted a byte
 * towards 256, which it never reaches. Within a row a word is DISPLAY_NUMBER_OF_COLUMNS at most,
 * which keeps both in range. Its first pixel is where SetNextWordToClearInColumn(), the one
 * caller, left current_column_ and current_row_.
 */
void AnimationExplodeWords::SetWordLength() {
  current_word_length_ = 1u;
  for (uint_fast8_t column{static_cast<uint_fast8_t>(current_column_ + 1u)};
       column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    if (!Display::GetInstance().GetPixel(static_cast<byte>(column), current_row_)) {
      break;
    }
    current_word_length_++;
  }
}
