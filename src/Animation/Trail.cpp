// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of a trail along its path.
 */

#include "Trail.h"

#include "Animation.h"

void Trail::Reset() {
  head_ = 0u;
  tail_ = 0u;
}

bool Trail::Step(ClockWords::WordsListType const& clock_words_table, PathType path,
                 uint8_t length) {
  Display& display{Display::GetInstance()};
  // The head's pixel first, so that on the last steps, where head and tail meet on the last pixel,
  // the tail has the last word. A path gives pixels on the grid, so neither write can fail.
  static_cast<void>(display.SetPixel(path(head_)));

  bool const is_full_length{(head_ - tail_) == length};
  bool const is_head_at_the_end{head_ >= (DISPLAY_NUMBER_OF_LEDS - 1u)};
  if (is_full_length || (is_head_at_the_end && (tail_ < DISPLAY_NUMBER_OF_LEDS))) {
    Display::IndexType const tail_index{path(tail_)};
    if (!Animation::IsPixelPartOfClockWords(clock_words_table, tail_index)) {
      static_cast<void>(display.ClearPixel(tail_index));
    }
    tail_++;
  }
  if (!is_head_at_the_end) {
    head_++;
  }
  return tail_ < DISPLAY_NUMBER_OF_LEDS;
}
