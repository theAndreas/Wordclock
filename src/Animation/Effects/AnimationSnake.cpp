// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the snake animation.
 */

#include "AnimationSnake.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "utl/bit.h"

void AnimationSnake::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationSnake::SetTime(byte hour, byte minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    snake_begin_index_ = 0u;
    snake_end_index_ = 0u;
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationSnake::Task() {
  if (state_ == StateType::kSetTime) {
    byte const snake_end_index_trans = TransformToSerpentine(snake_end_index_);
    Display::GetInstance().SetPixel(TransformToSerpentine(snake_begin_index_));

    if ((snake_begin_index_ - snake_end_index_) == ANIMATION_SNAKE_LENGTH ||
        (snake_begin_index_ >= DISPLAY_NUMBER_OF_LEDS - 1u &&
         snake_end_index_ < DISPLAY_NUMBER_OF_LEDS)) {
      if (!IsPixelPartOfClockWords(clock_words_table_, snake_end_index_trans)) {
        Display::GetInstance().ClearPixel(snake_end_index_trans);
      }
      snake_end_index_++;
    }
    if (snake_begin_index_ < DISPLAY_NUMBER_OF_LEDS - 1u) {
      snake_begin_index_++;
    }
    if (snake_end_index_ >= DISPLAY_NUMBER_OF_LEDS) {
      FinishWithClockWords(clock_words_table_);
    }
  }
}

void AnimationSnake::Reset() {
  snake_begin_index_ = 0u;
  snake_end_index_ = 0u;
  snake_state_ = SnakeStateType::kToRight;
}

byte AnimationSnake::TransformToSerpentine(byte column, byte row) {
  // An odd row runs from right to left.
  byte const column_in_row{utl::Bit<byte>::ReadBit(row, 0u)
                               ? static_cast<byte>(DISPLAY_NUMBER_OF_COLUMNS - column - 1u)
                               : column};
  return static_cast<byte>((row * DISPLAY_NUMBER_OF_COLUMNS) + column_in_row);
}

byte AnimationSnake::TransformToSerpentine(byte index) {
  byte const column = Display::GetInstance().IndexToColumn(index);
  byte const row = Display::GetInstance().IndexToRow(index);

  return TransformToSerpentine(column, row);
}
