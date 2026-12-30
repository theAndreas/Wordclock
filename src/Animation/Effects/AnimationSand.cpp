// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the sand animation.
 */

#include "AnimationSand.h"

#include "Display.h"
#include "Display/display_words.h"
#include "utl/min_max.h"

void AnimationSand::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationSand::SetTime(uint8_t hour, uint8_t minute) {
  utl::Status const return_value{TakeTime(hour, minute, clock_words_table_)};
  if (return_value.IsOk()) {
    risen_ = 0u;
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationSand::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationSand::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  risen_ = 0u;
}

void AnimationSand::ClearTimeTask() {
  bool has_any_moved{false};

  // From the second row from the bottom up, so that a grain makes room for the one above it and
  // none falls twice in a step.
  for (uint_fast8_t rows_left{DISPLAY_NUMBER_OF_ROWS - 1u}; rows_left > 0u; rows_left--) {
    auto const row{static_cast<uint8_t>(rows_left - 1u)};
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      bool const has_moved{DropGrain(static_cast<uint8_t>(column), row)};
      has_any_moved = has_any_moved || has_moved;
    }
  }

  if (!has_any_moved) {
    // Nothing fell, so nothing changed on this step: it is the first of the second half instead.
    state_ = StateType::kSetTime;
    SetTimeTask();
  }
}

void AnimationSand::SetTimeTask() {
  if (risen_ < DISPLAY_NUMBER_OF_ROWS) {
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      DrawRisingColumn(static_cast<uint8_t>(column));
    }
    risen_++;
  } else {
    FinishWithClockWords(clock_words_table_);
  }
}

bool AnimationSand::DropGrain(uint8_t column, uint8_t row) {
  if (!Display::GetInstance().GetPixel(column, row)) {
    return false;
  }

  // Every other column looks to the other side first, so that the heap leans to neither.
  bool const is_left_first{(column % 2u) == 0u};
  int8_t const first_side{is_left_first ? int8_t{-1} : int8_t{1}};
  auto const other_side{static_cast<int8_t>(-first_side)};
  return MoveGrain(column, row, 0) || MoveGrain(column, row, first_side) ||
         MoveGrain(column, row, other_side);
}

// Moves the grain to the row below, side columns to the right, if that lies on the grid and is
// free. The column left of the first one is 255, past the last one as well.
bool AnimationSand::MoveGrain(uint8_t column, uint8_t row, int8_t side) {
  Display& display{Display::GetInstance()};
  auto const target_column{static_cast<uint8_t>(column + side)};
  auto const row_below{static_cast<uint8_t>(row + 1u)};
  if ((target_column >= DISPLAY_NUMBER_OF_COLUMNS) || display.GetPixel(target_column, row_below)) {
    return false;
  }

  // Both lie on the grid, so neither write can fail.
  static_cast<void>(display.ClearPixel(column, row));
  static_cast<void>(display.SetPixel(target_column, row_below));
  return true;
}

void AnimationSand::DrawRisingColumn(uint8_t column) const {
  Display& display{Display::GetInstance()};
  // The row the next letter lies in while it is part of the heap: a row higher for each letter
  // of the column below it.
  uint_fast8_t heap_row{DISPLAY_NUMBER_OF_ROWS - 1u};

  for (uint_fast8_t rows_left{DISPLAY_NUMBER_OF_ROWS}; rows_left > 0u; rows_left--) {
    auto const row{static_cast<uint8_t>(rows_left - 1u)};
    // Before the letter is drawn, which never lies above its own row. The writes stay on the
    // grid, so none can fail.
    static_cast<void>(display.ClearPixel(column, row));
    if (IsPixelPartOfClockWords(clock_words_table_, column, row)) {
      auto const way{static_cast<uint8_t>(heap_row - row)};
      auto const shown_row{static_cast<uint8_t>(heap_row - utl::Min(risen_, way))};
      static_cast<void>(display.SetPixel(column, shown_row));
      heap_row--;
    }
  }
}
