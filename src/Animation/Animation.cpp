// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the animation base class does itself.
 */

#include "Animation.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"
#include "DisplayWord.h"

bool Animation::IsPixelPartOfClockWords(ClockWords::WordsListType const clock_words_table,
                                        uint8_t column, uint8_t row) {
  for (display_words::WordIdType const word_id : clock_words_table) {
    if (word_id == display_words::WordIdType::kNone) {
      break;
    }
    DisplayWord const word{display_words::GetDisplayWord(word_id)};
    if ((word.GetRow() == row) && (column >= word.GetColumn()) &&
        (column < (word.GetColumn() + word.GetLength()))) {
      return true;
    }
  }
  return false;
}

bool Animation::IsPixelPartOfClockWords(ClockWords::WordsListType const clock_words_table,
                                        uint8_t index) {
  uint8_t const row{static_cast<uint8_t>(index / DISPLAY_NUMBER_OF_COLUMNS)};
  uint8_t const column{static_cast<uint8_t>(index % DISPLAY_NUMBER_OF_COLUMNS)};

  return IsPixelPartOfClockWords(clock_words_table, column, row);
}

uint8_t Animation::SelectByTime(uint8_t hour, uint8_t minute, uint8_t number_of_values) {
  return ScaleHash(HashTime(hour, minute), number_of_values);
}

uint8_t Animation::HashTime(uint8_t hour, uint8_t minute) {
  /*
   * Lets an animation vary from minute to minute without keeping a random generator
   * of its own. A plain modulo of the minute would not do, because it walks through
   * the values in a fixed order; two multiplications with an xor fold in between
   * scatter them as a random generator would.
   */
  uint8_t const hash{static_cast<uint8_t>(((hour * kMinutesPerHour) + minute) * kSelectHashFactor)};
  return static_cast<uint8_t>(FoldHash(hash) * kSelectHashFactor);
}

bool Animation::TurnPixelToClockWords(ClockWords::WordsListType const& clock_words_table,
                                      uint8_t index) {
  if (!Display::IsIndexValid(index)) {
    return false;
  }

  Display& display{Display::GetInstance()};
  bool const is_lit{display.GetPixel(index)};
  bool const is_part_of_clock_words{IsPixelPartOfClockWords(clock_words_table, index)};
  if (is_lit == is_part_of_clock_words) {
    return false;
  }

  // The index lies on the grid, so neither write can fail.
  if (is_part_of_clock_words) {
    static_cast<void>(display.SetPixel(index));
  } else {
    static_cast<void>(display.ClearPixel(index));
  }
  return true;
}

Animation::CentreOffsetType Animation::ToCentreOffset(uint8_t column, uint8_t row) {
  // Twice the column minus the last column, and the same of the rows.
  constexpr int kLastColumn{static_cast<int>(DISPLAY_NUMBER_OF_COLUMNS) - 1};
  constexpr int kLastRow{static_cast<int>(DISPLAY_NUMBER_OF_ROWS) - 1};
  return CentreOffsetType{static_cast<int8_t>((2 * static_cast<int>(column)) - kLastColumn),
                          static_cast<int8_t>((2 * static_cast<int>(row)) - kLastRow)};
}

utl::Status Animation::TakeTime(uint8_t hour, uint8_t minute,
                                ClockWords::WordsListType& clock_words_table) const {
  utl::Status const return_value{
      Clock::GetInstance().GetClockWords(hour, minute, clock_words_table)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return AnimationError::kBusy;
  }
  return return_value;
}

void Animation::FinishWithClockWords(ClockWords::WordsListType const& clock_words_table) {
  Display::GetInstance().Clear();
  Clock::SetTime(clock_words_table);
  state_ = StateType::kIdle;
}

// The time was checked when the animation took it, by its Init().
void Animation::FinishWithTime(uint8_t hour, uint8_t minute) {
  Display::GetInstance().Clear();
  static_cast<void>(Clock::GetInstance().SetTime(hour, minute));
  state_ = StateType::kIdle;
}

utl::Status Animation::Show() { return Display::GetInstance().Show(); }
