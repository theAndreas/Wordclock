// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The letters that go and come from the time on the display to a new one.
 */

#include "LetterChange.h"

#include "Animation.h"
#include "utl/bit.h"

void LetterChange::Reset() { previous_rows_.fill(0u); }

void LetterChange::TakeFromDisplay() {
  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    previous_rows_[row] = Display::GetInstance().GetPixelRow(static_cast<uint8_t>(row));
  }
}

LetterChange::ChangesType LetterChange::SetLevels(
    ClockWords::WordsListType const& clock_words_table, LevelsType levels) const {
  ChangesType changes{false, false};

  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      auto const column_index{static_cast<uint8_t>(column)};
      auto const row_index{static_cast<uint8_t>(row)};
      bool const was_lit{WasPixelLit(column_index, row_index)};
      bool const will_be_lit{
          Animation::IsPixelPartOfClockWords(clock_words_table, column_index, row_index)};

      // Every step, rather than once a level is reached: a change of the colour rewrites a
      // dimmed pixel at full brightness, and the next step puts it back.
      if (was_lit && !will_be_lit) {
        changes.is_any_going = true;
        Display::GetInstance().SetPixel(column_index, row_index, levels.going);
      } else if (!was_lit && will_be_lit) {
        changes.is_any_coming = true;
        Display::GetInstance().SetPixel(column_index, row_index, levels.coming);
      } else {
        // The letter stays as it is: lit in both times, or in neither.
      }
    }
  }
  return changes;
}

bool LetterChange::WasPixelLit(uint8_t column, uint8_t row) const {
  return utl::Bit<Display::PixelRowType>::ReadBit(previous_rows_[row], column);
}
