// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the teletype animation.
 */

#include "AnimationTeletype.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"

void AnimationTeletype::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationTeletype::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    current_word_index_ = 0u;
    current_char_index_ = 0u;
    current_word_length_ =
        display_words::GetDisplayWordLength(clock_words_table_[current_word_index_]);
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationTeletype::Task() {
  if (state_ == StateType::kSetTime) {
    if (current_char_index_ >= current_word_length_) {
      if (!SetNextWordIndex()) {
        FinishWithClockWords(clock_words_table_);
        return;
      }
      current_char_index_ = 0u;
      current_word_length_ =
          display_words::GetDisplayWordLength(clock_words_table_[current_word_index_]);
    }
    current_char_index_++;
    Display::GetInstance().SetWord(clock_words_table_[current_word_index_], current_char_index_);
  }
}

void AnimationTeletype::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  current_word_index_ = 0u;
  current_word_length_ = 0u;
  current_char_index_ = 0u;
}

bool AnimationTeletype::SetNextWordIndex() {
  if ((current_word_index_ + 1u) < static_cast<uint8_t>(clock_words_table_.size())) {
    current_word_index_++;
    return true;
  }
  return false;
}
