// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the dissolve animation.
 */

#include "AnimationDissolve.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"
#include "utl/bit.h"

void AnimationDissolve::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationDissolve::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    seed_ = HashTime(hour, minute);
    position_ = 0u;
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationDissolve::Task() {
  if (state_ == StateType::kSetTime) {
    SetTimeTask();
  }
}

void AnimationDissolve::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  position_ = 0u;
  seed_ = 0u;
}

void AnimationDissolve::SetTimeTask() {
  bool is_turned{false};

  while (!is_turned && (position_ < kNumberOfPositions)) {
    Display::IndexType const index{ToIndex(static_cast<uint8_t>(position_))};
    position_++;
    is_turned = Display::IsIndexValid(index) && TurnPixel(index);
  }

  if (!is_turned) {
    FinishWithClockWords(clock_words_table_);
  }
}

// Whether the pixel at index had to turn to show the new time, which it then does. The caller
// checked that the index lies on the grid, so the writes cannot fail.
bool AnimationDissolve::TurnPixel(Display::IndexType index) const {
  Display& display{Display::GetInstance()};
  bool const is_lit{display.GetPixel(index)};
  bool const is_part_of_new_time{IsPixelPartOfClockWords(clock_words_table_, index)};

  if (is_lit == is_part_of_new_time) {
    return false;
  }
  if (is_part_of_new_time) {
    (void)display.SetPixel(index);
  } else {
    (void)display.ClearPixel(index);
  }
  return true;
}

Display::IndexType AnimationDissolve::ToIndex(uint8_t position) const {
  /*
   * Calculated instead of stored: an array of the order would be the largest member of this class
   * and grow the animations' variant. Each step of the hash maps the 256 values of a byte onto
   * themselves, a multiplication by an odd factor, an xor and the fold, so every position gives
   * another pixel and every pixel comes once; the values past the last pixel are passed over.
   * The seed goes in between the two multiplications rather than onto the position: added to the
   * position, the order of the next minute would be this one moved on by a step.
   */
  auto hash{static_cast<uint8_t>(position * kOrderHashFactor)};
  hash = FoldHash(utl::Bit<uint8_t>::ToggleBitGroup(hash, seed_));

  return static_cast<Display::IndexType>(hash * kOrderHashFactor);
}
