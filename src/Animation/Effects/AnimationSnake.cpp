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

void AnimationSnake::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationSnake::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    trail_.Reset();
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationSnake::Task() {
  if ((state_ == StateType::kSetTime) &&
      !trail_.Step(clock_words_table_, &ToSerpentine, ANIMATION_SNAKE_LENGTH)) {
    FinishWithClockWords(clock_words_table_);
  }
}

void AnimationSnake::Reset() {
  trail_.Reset();
  snake_state_ = SnakeStateType::kToRight;
}

Display::IndexType AnimationSnake::ToSerpentine(uint8_t position) {
  return Display::TransformToSerpentine(position);
}
