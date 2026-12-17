// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the crossfade animation.
 */

#include "AnimationCrossfade.h"

#include "AnimationError.h"
#include "Clock.h"

void AnimationCrossfade::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationCrossfade::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    letter_change_.TakeFromDisplay();
    step_ = 0u;
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationCrossfade::Task() {
  if (state_ == StateType::kSetTime) {
    FadeTask();
  }
}

void AnimationCrossfade::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  letter_change_.Reset();
  step_ = 0u;
}

void AnimationCrossfade::FadeTask() {
  step_++;
  LetterChange::LevelsType const levels{
      LetterChange::ToLevel(static_cast<uint8_t>(LetterChange::kSteps - step_)),
      LetterChange::ToLevel(step_)};
  LetterChange::ChangesType const changes{letter_change_.SetLevels(clock_words_table_, levels)};

  bool const is_any_change{changes.is_any_going || changes.is_any_coming};
  if (!is_any_change || (step_ >= LetterChange::kSteps)) {
    FinishWithClockWords(clock_words_table_);
  }
}
