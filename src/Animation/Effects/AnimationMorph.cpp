// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the morph animation.
 */

#include "AnimationMorph.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "utl/bit.h"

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
    for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
      previous_rows_[row] = Display::GetInstance().GetPixelRow(static_cast<uint8_t>(row));
    }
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
  previous_rows_.fill(0u);
  step_ = 0u;
}

void AnimationMorph::ClearTimeTask() {
  step_++;
  uint8_t const level{CalcLevel(static_cast<uint8_t>(kStepsPerHalf - step_))};
  bool is_any_going{false};

  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (IsPixelGoing(static_cast<uint8_t>(column), static_cast<uint8_t>(row))) {
        is_any_going = true;
        // Every step, rather than only once: a change of the colour rewrites a dimmed pixel at
        // full brightness, and the next step puts it back. The last step's level of 0 turns it
        // off.
        Display::GetInstance().SetPixel(static_cast<uint8_t>(column), static_cast<uint8_t>(row),
                                        level);
      }
    }
  }

  bool const is_half_done{!is_any_going || (step_ >= kStepsPerHalf)};
  if (is_half_done) {
    state_ = StateType::kSetTime;
    step_ = 0u;
  }
  // Nothing went, so nothing changed on this step: it is the first of the second half instead.
  if (!is_any_going) {
    SetTimeTask();
  }
}

void AnimationMorph::SetTimeTask() {
  step_++;
  uint8_t const level{CalcLevel(step_)};
  bool is_any_coming{false};

  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (IsPixelComing(static_cast<uint8_t>(column), static_cast<uint8_t>(row))) {
        is_any_coming = true;
        Display::GetInstance().SetPixel(static_cast<uint8_t>(column), static_cast<uint8_t>(row),
                                        level);
      }
    }
  }

  if (!is_any_coming || (step_ >= kStepsPerHalf)) {
    FinishWithClockWords(clock_words_table_);
  }
}

bool AnimationMorph::WasPixelLit(uint8_t column, uint8_t row) const {
  return utl::Bit<Display::PixelRowType>::ReadBit(previous_rows_[row], column);
}

bool AnimationMorph::IsPixelGoing(uint8_t column, uint8_t row) const {
  return WasPixelLit(column, row) && !IsPixelPartOfClockWords(clock_words_table_, column, row);
}

bool AnimationMorph::IsPixelComing(uint8_t column, uint8_t row) const {
  return !WasPixelLit(column, row) && IsPixelPartOfClockWords(clock_words_table_, column, row);
}

uint8_t AnimationMorph::CalcLevel(uint8_t steps_lit) {
  // In unsigned, as the product does not fit a uint8_t: at most 255 times kStepsPerHalf.
  return static_cast<uint8_t>((static_cast<unsigned>(kLevelFull) * steps_lit) / kStepsPerHalf);
}
