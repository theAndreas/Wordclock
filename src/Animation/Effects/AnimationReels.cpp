// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the reels animation.
 */

#include "AnimationReels.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"
#include "Transformation/transformation.h"

namespace {

// The step after which the last reel has stopped.
constexpr uint8_t kLastStop{((DISPLAY_NUMBER_OF_COLUMNS - 1u) * AnimationReels::kStopDelay) +
                            DISPLAY_NUMBER_OF_ROWS};

}  // namespace

void AnimationReels::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationReels::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    step_ = 0u;
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationReels::Task() {
  if (state_ == StateType::kSetTime) {
    SetTimeTask();
  }
}

void AnimationReels::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  step_ = 0u;
}

void AnimationReels::SetTimeTask() {
  if (step_ < kLastStop) {
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      TurnReel(static_cast<uint8_t>(column));
    }
    step_++;
  } else {
    FinishWithClockWords(clock_words_table_);
  }
}

void AnimationReels::TurnReel(uint8_t column) {
  auto const start{static_cast<uint8_t>(column * kStopDelay)};

  // The column lies on the grid, as the caller walks it: neither the shift nor the pixel can fail.
  if (step_ < start) {
    static_cast<void>(transformation::ShiftColumnDown(column, true));
  } else if (step_ < (start + DISPLAY_NUMBER_OF_ROWS)) {
    /*
     * As AnimationRoll feeds the edge: the row that comes in on step n of the reel's own is the
     * one that ends up n rows below the top, so it is taken from the bottom of the new time up.
     */
    auto const row{static_cast<uint8_t>(DISPLAY_NUMBER_OF_ROWS - 1u - (step_ - start))};
    static_cast<void>(transformation::ShiftColumnDown(column));
    if (IsPixelPartOfClockWords(clock_words_table_, column, row)) {
      static_cast<void>(Display::GetInstance().SetPixel(column, 0u));
    }
  } else {
    // Stopped on the new time.
  }
}
