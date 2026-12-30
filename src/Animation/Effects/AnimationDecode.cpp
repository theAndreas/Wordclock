// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the decode animation.
 */

#include "AnimationDecode.h"

#include "Display.h"
#include "Display/display_words.h"
#include "utl/bit.h"

// Every pixel a letter is the most the steps have to count.
static_assert((DISPLAY_NUMBER_OF_LEDS * AnimationDecode::kStepsPerLetter) < UINT8_MAX,
              "AnimationDecode: the steps no longer fit step_, please widen it");

void AnimationDecode::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationDecode::SetTime(uint8_t hour, uint8_t minute) {
  utl::Status const return_value{TakeTime(hour, minute, clock_words_table_)};
  if (return_value.IsOk()) {
    step_ = 0u;
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationDecode::Task() {
  if (state_ == StateType::kSetTime) {
    SetTimeTask();
  }
}

void AnimationDecode::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  step_ = 0u;
}

void AnimationDecode::SetTimeTask() {
  auto const locked{static_cast<uint_fast8_t>(step_ / kStepsPerLetter)};
  uint_fast8_t letters{0u};

  for (uint_fast8_t position{0u}; position < DISPLAY_NUMBER_OF_LEDS; position++) {
    auto const index{static_cast<uint8_t>(position)};
    bool is_locked{false};
    if (IsPixelPartOfClockWords(clock_words_table_, index)) {
      is_locked = letters < locked;
      letters++;
    }
    // On the grid: the write cannot fail.
    static_cast<void>(Display::GetInstance().WritePixel(index, is_locked || IsFlickering(index)));
  }

  step_++;
  if (locked >= letters) {
    FinishWithClockWords(clock_words_table_);
  }
}

bool AnimationDecode::IsFlickering(uint8_t index) const {
  /*
   * A hash of the pixel and the step rather than a random number, which would need a state: each
   * step of it maps the 256 values of a byte onto themselves, so every choice has about as many
   * pixels as the last.
   */
  constexpr uint8_t kFlickering{32u};
  uint8_t const mixed{utl::Bit<uint8_t>::ToggleBitGroup(Scatter(index), Scatter(step_))};
  return Scatter(FoldHash(mixed)) < kFlickering;
}
