// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the morph animation.
 */

#include "AnimationMorph.h"

#include "AnimationError.h"
#include "Clock.h"

void AnimationMorph::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationMorph::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    letter_change_.TakeFromDisplay();
    step_ = 0u;
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationMorph::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationMorph::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  letter_change_.Reset();
  step_ = 0u;
}

void AnimationMorph::ClearTimeTask() {
  step_++;
  // The last step's level of 0 turns the letters that go off. Those that come are dark until
  // the second half, and stay so.
  LetterChange::LevelsType const levels{
      LetterChange::ToLevel(static_cast<uint8_t>(kStepsPerHalf - step_)), 0u};
  LetterChange::ChangesType const changes{letter_change_.SetLevels(clock_words_table_, levels)};

  bool const is_half_done{!changes.is_any_going || (step_ >= kStepsPerHalf)};
  if (is_half_done) {
    state_ = StateType::kSetTime;
    step_ = 0u;
  }
  // Nothing went, so nothing changed on this step: it is the first of the second half instead.
  if (!changes.is_any_going) {
    SetTimeTask();
  }
}

void AnimationMorph::SetTimeTask() {
  step_++;
  // The letters that went are dark since the first half, and stay so.
  LetterChange::ChangesType const changes{
      letter_change_.SetLevels(clock_words_table_, {0u, LetterChange::ToLevel(step_)})};

  if (!changes.is_any_coming || (step_ >= kStepsPerHalf)) {
    FinishWithClockWords(clock_words_table_);
  }
}
