// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the ripple animation.
 */

#include "AnimationRipple.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"

void AnimationRipple::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationRipple::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    radius_ = 0u;
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationRipple::Task() {
  if (state_ == StateType::kSetTime) {
    SetTimeTask();
  }
}

void AnimationRipple::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  radius_ = 0u;
}

void AnimationRipple::SetTimeTask() {
  /*
   * Compared as squares, so that no root is taken: a pixel lies inside the ring if the square of
   * its distance is below the square of the inner radius.
   */
  unsigned const inner{static_cast<unsigned>(radius_) * radius_};
  unsigned const outer_radius{static_cast<unsigned>(radius_) + kRingWidth};
  unsigned const outer{outer_radius * outer_radius};
  bool is_any_outside{false};

  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      auto const column_index{static_cast<uint8_t>(column)};
      auto const row_index{static_cast<uint8_t>(row)};
      unsigned const distance{DistanceSquared(column_index, row_index)};

      if (distance < inner) {
        (void)TurnPixelToClockWords(clock_words_table_,
                                    Display::ColumnAndRowToIndex(column_index, row_index));
      } else {
        is_any_outside = true;
        if (distance < outer) {
          // On the grid, as the loops walk it: the write cannot fail.
          (void)Display::GetInstance().SetPixel(column_index, row_index);
        }
      }
    }
  }

  if (is_any_outside) {
    radius_++;
  } else {
    FinishWithClockWords(clock_words_table_);
  }
}

unsigned AnimationRipple::DistanceSquared(uint8_t column, uint8_t row) {
  /*
   * In half pixels, so that the centre of a grid with an even number of columns or rows, which
   * lies between two of them, is a whole number too: twice the column minus the last column.
   */
  constexpr int kLastColumn{static_cast<int>(DISPLAY_NUMBER_OF_COLUMNS) - 1};
  constexpr int kLastRow{static_cast<int>(DISPLAY_NUMBER_OF_ROWS) - 1};
  int const dx{(2 * static_cast<int>(column)) - kLastColumn};
  int const dy{(2 * static_cast<int>(row)) - kLastRow};
  return static_cast<unsigned>((dx * dx) + (dy * dy));
}
