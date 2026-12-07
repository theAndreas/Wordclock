// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the animation base class does itself.
 */

#include "Animation.h"

#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"
#include "DisplayWord.h"

bool Animation::IsPixelPartOfClockWords(ClockWords::WordsListType const clock_words_table,
                                        byte column, byte row) {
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
                                        byte index) {
  byte const row{static_cast<byte>(index / DISPLAY_NUMBER_OF_COLUMNS)};
  byte const column{static_cast<byte>(index % DISPLAY_NUMBER_OF_COLUMNS)};

  return IsPixelPartOfClockWords(clock_words_table, column, row);
}

byte Animation::SelectByTime(byte hour, byte minute, byte number_of_values) {
  /*
   * Lets an animation vary from minute to minute without keeping a random generator
   * of its own. A plain modulo of the minute would not do, because it walks through
   * the values in a fixed order; two multiplications with an xor fold in between
   * scatter them as a random generator would.
   */
  byte hash{static_cast<byte>(((hour * kMinutesPerHour) + minute) * kSelectHashFactor)};
  hash = static_cast<byte>(FoldHash(hash) * kSelectHashFactor);

  return ScaleHash(hash, number_of_values);
}

void Animation::FinishWithClockWords(ClockWords::WordsListType const& clock_words_table) {
  Display::GetInstance().Clear();
  Clock::SetTime(clock_words_table);
  state_ = StateType::kIdle;
}

// The time was checked when the animation took it, by its Init().
void Animation::FinishWithTime(byte hour, byte minute) {
  Display::GetInstance().Clear();
  (void)Clock::GetInstance().SetTime(hour, minute);
  state_ = StateType::kIdle;
}

utl::Status Animation::Show() { return Display::GetInstance().Show(); }
