// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the clock words do themselves: comparison and the flat word list.
 */

#include "ClockWords.h"

ClockWords::WordsListType ClockWords::GetWordsList() const {
  WordsListType clock_words;
  uint8_t clock_words_index{0};

  if (show_it_is_) {
    /*
     * Every element is written before it is returned, the last loop filling what the words
     * left with kNone; cppcheck does not see that through utl::array's operator[]. Filling
     * the list first, or value-initialising it, would cost 18 and 22 bytes of flash.
     */
    // cppcheck-suppress uninitvar
    clock_words[clock_words_index++] = display_words::WordIdType::kEs;
    clock_words[clock_words_index++] = display_words::WordIdType::kIst;
  }
  for (uint_fast8_t index{0}; index < kMaxNumberOfMinuteWords; index++) {
    if (minute_words_[index] != display_words::WordIdType::kNone) {
      clock_words[clock_words_index++] = minute_words_[index];
    }
  }
  for (uint_fast8_t index{0}; index < kMaxNumberOfHourWords; index++) {
    if (hour_words_[index] != display_words::WordIdType::kNone) {
      clock_words[clock_words_index++] = hour_words_[index];
    }
  }
  for (uint_fast8_t index{clock_words_index}; index < kMaxNumberOfWords; index++) {
    clock_words[index] = display_words::WordIdType::kNone;
  }
  return clock_words;
}
