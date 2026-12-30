// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the life animation.
 */

#include "AnimationLife.h"

#include "Display.h"
#include "Display/display_words.h"
#include "utl/bitset.h"

void AnimationLife::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationLife::SetTime(uint8_t hour, uint8_t minute) {
  utl::Status const return_value{TakeTime(hour, minute, clock_words_table_)};
  if (return_value.IsOk()) {
    step_ = 0u;
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationLife::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationLife::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  letter_change_.Reset();
  step_ = 0u;
}

void AnimationLife::ClearTimeTask() {
  step_++;
  bool const has_changed{ShowNextGeneration()};

  if (!has_changed || (step_ >= kGenerations)) {
    letter_change_.TakeFromDisplay();
    step_ = 0u;
    state_ = StateType::kSetTime;
  }
}

void AnimationLife::SetTimeTask() {
  step_++;
  // Which letters changed does not matter: the fade takes its steps whatever is left alive.
  static_cast<void>(letter_change_.SetLevels(clock_words_table_, LetterChange::ToCrossfade(step_)));

  if (step_ >= LetterChange::kSteps) {
    FinishWithClockWords(clock_words_table_);
  }
}

// Returns whether the next generation differs from the one before.
bool AnimationLife::ShowNextGeneration() {
  // Computed whole before a pixel is written, as every pixel reads its neighbours.
  utl::bitset<DISPLAY_NUMBER_OF_LEDS> next{};
  for (uint_fast8_t position{0u}; position < DISPLAY_NUMBER_OF_LEDS; position++) {
    auto const index{static_cast<uint8_t>(position)};
    next.set(index, IsAliveNext(Display::IndexToColumn(index), Display::IndexToRow(index)));
  }

  Display& display{Display::GetInstance()};
  bool has_changed{false};
  for (uint_fast8_t position{0u}; position < DISPLAY_NUMBER_OF_LEDS; position++) {
    auto const index{static_cast<uint8_t>(position)};
    bool const is_alive{next[index]};
    has_changed = has_changed || (is_alive != display.GetPixel(index));
    // On the grid: the write cannot fail.
    static_cast<void>(display.WritePixel(index, is_alive));
  }
  return has_changed;
}

bool AnimationLife::IsAliveNext(uint8_t column, uint8_t row) {
  /*
   * The pixel is counted with its neighbours, which spares leaving it out: three in all are three
   * neighbours of a dark pixel or two of a lit one, and four keep a lit one, which has three. A
   * neighbour off the grid reads as dark, the column left of the first one, 255, among them.
   */
  constexpr uint8_t kSide{3u};
  constexpr uint8_t kAlive{3u};
  constexpr uint8_t kUnchanged{4u};
  Display const& display{Display::GetInstance()};
  uint_fast8_t alive{0u};
  for (uint_fast8_t down{0u}; down < kSide; down++) {
    for (uint_fast8_t across{0u}; across < kSide; across++) {
      auto const neighbour_column{static_cast<uint8_t>((column + across) - 1u)};
      auto const neighbour_row{static_cast<uint8_t>((row + down) - 1u)};
      if (display.GetPixel(neighbour_column, neighbour_row)) {
        alive++;
      }
    }
  }
  return (alive == kAlive) || ((alive == kUnchanged) && display.GetPixel(column, row));
}
