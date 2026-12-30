// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the curtain animation.
 */

#include "AnimationCurtain.h"

#include "Display.h"
#include "Display/display_words.h"
#include "utl/min_max.h"

void AnimationCurtain::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationCurtain::SetTime(uint8_t hour, uint8_t minute) {
  utl::Status const return_value{TakeTime(hour, minute, clock_words_table_)};
  if (return_value.IsOk()) {
    hem_ = 0u;
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationCurtain::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationCurtain::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  hem_ = 0u;
}

void AnimationCurtain::ClearTimeTask() {
  for (uint_fast8_t position{0u}; position < DISPLAY_NUMBER_OF_COLUMNS; position++) {
    auto const column{static_cast<uint8_t>(position)};
    uint8_t const distance{ToDistanceFromEdge(column)};
    if (distance <= hem_) {
      DrawColumn(column, distance == hem_);
    }
  }

  if (hem_ < kMiddle) {
    hem_++;
  } else {
    state_ = StateType::kSetTime;
  }
}

void AnimationCurtain::SetTimeTask() {
  if (hem_ == 0u) {
    FinishWithClockWords(clock_words_table_);
    return;
  }

  hem_--;
  for (uint_fast8_t position{0u}; position < DISPLAY_NUMBER_OF_COLUMNS; position++) {
    auto const column{static_cast<uint8_t>(position)};
    uint8_t const distance{ToDistanceFromEdge(column)};
    if (distance == hem_) {
      DrawColumn(column, true);
    } else if (distance > hem_) {
      UncoverColumn(column);
    } else {
      // Behind the hem, dark since the curtain closed.
    }
  }
}

uint8_t AnimationCurtain::ToDistanceFromEdge(uint8_t column) {
  auto const from_right{static_cast<uint8_t>(DISPLAY_NUMBER_OF_COLUMNS - 1u - column)};
  return utl::Min(column, from_right);
}

void AnimationCurtain::DrawColumn(uint8_t column, bool is_lit) {
  constexpr Display::PixelColumnType kEveryRow{UINT16_MAX};
  constexpr Display::PixelColumnType kNoRow{0u};
  // On the grid, as the caller walks it: the write cannot fail.
  static_cast<void>(Display::GetInstance().SetPixelColumn(column, is_lit ? kEveryRow : kNoRow));
}

void AnimationCurtain::UncoverColumn(uint8_t column) const {
  for (uint_fast8_t position{0u}; position < DISPLAY_NUMBER_OF_ROWS; position++) {
    auto const row{static_cast<uint8_t>(position)};
    bool const is_lit{IsPixelPartOfClockWords(clock_words_table_, column, row)};
    // On the grid, as the caller walks it: the write cannot fail.
    static_cast<void>(Display::GetInstance().WritePixel(column, row, is_lit));
  }
}
