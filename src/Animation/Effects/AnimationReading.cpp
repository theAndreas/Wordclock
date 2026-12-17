// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the reading animation.
 */

#include "AnimationReading.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display/display_words.h"

void AnimationReading::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationReading::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    position_ = 0u;
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationReading::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationReading::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  position_ = 0u;
}

void AnimationReading::ClearTimeTask() {
  Display::IndexType const start{FindLitPixel()};
  if (start < DISPLAY_NUMBER_OF_LEDS) {
    Display& display{Display::GetInstance()};
    uint8_t const row{Display::IndexToRow(start)};
    uint_fast8_t column{Display::IndexToColumn(start)};
    // The pixels lie on the grid, as the loop stays in the row: neither read nor write can fail.
    for (; (column < DISPLAY_NUMBER_OF_COLUMNS) &&
           display.GetPixel(static_cast<uint8_t>(column), row);
         column++) {
      static_cast<void>(display.ClearPixel(static_cast<uint8_t>(column), row));
    }
    position_ = static_cast<Display::IndexType>((row * DISPLAY_NUMBER_OF_COLUMNS) + column);
  } else {
    state_ = StateType::kSetTime;
    position_ = 0u;
    SetTimeTask();
  }
}

void AnimationReading::SetTimeTask() {
  display_words::WordIdType const word_id{FindNextWord()};
  if (word_id != display_words::WordIdType::kNone) {
    // A word of the clock's table, which the display knows: lighting it cannot fail.
    static_cast<void>(Display::GetInstance().SetWord(word_id));
    position_ = static_cast<Display::IndexType>(ToStart(word_id) + 1u);
  } else {
    FinishWithClockWords(clock_words_table_);
  }
}

Display::IndexType AnimationReading::FindLitPixel() const {
  Display const& display{Display::GetInstance()};
  for (uint_fast8_t index{position_}; index < DISPLAY_NUMBER_OF_LEDS; index++) {
    if (display.GetPixel(static_cast<Display::IndexType>(index))) {
      return static_cast<Display::IndexType>(index);
    }
  }
  return DISPLAY_NUMBER_OF_LEDS;
}

display_words::WordIdType AnimationReading::FindNextWord() const {
  display_words::WordIdType next{display_words::WordIdType::kNone};
  Display::IndexType next_start{DISPLAY_NUMBER_OF_LEDS};
  for (display_words::WordIdType const word_id : clock_words_table_) {
    if (word_id != display_words::WordIdType::kNone) {
      Display::IndexType const start{ToStart(word_id)};
      if ((start >= position_) && (start < next_start)) {
        next = word_id;
        next_start = start;
      }
    }
  }
  return next;
}

Display::IndexType AnimationReading::ToStart(display_words::WordIdType word_id) {
  return Display::ColumnAndRowToIndex(display_words::GetDisplayWordColumn(word_id),
                                      display_words::GetDisplayWordRow(word_id));
}
