// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Display/DisplayTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_DISPLAY_DISPLAYFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_DISPLAY_DISPLAYFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include "Display.h"
#include "Display/display_words.h"
#include "DisplayWord.h"
#include "utl/utility.h"

// The letters of the words on the display, which the tests of its words read.
class DisplayTest : public testing::Test {
 protected:
  // Whether the pixel at `column` and `row` is a letter of some word, which is what ClearWords()
  // turns off and what it has to leave alone otherwise.
  static bool IsPixelOfAWord(uint8_t column, uint8_t row) {
    for (uint8_t id{utl::to_underlying(display_words::WordIdType::kEs)};
         id < display_words::kNumberOfWords; id++) {
      DisplayWord const word{
          display_words::GetDisplayWord(static_cast<display_words::WordIdType>(id))};
      if ((word.GetRow() == row) && (column >= word.GetColumn()) &&
          (column < (word.GetColumn() + word.GetLength()))) {
        return true;
      }
    }
    return false;
  }

  // How many letters of the word are lit: all of them for a word that is shown, none for one
  // that is cleared, and anything in between for a clear that stopped half-way.
  static uint8_t LitLettersOf(display_words::WordIdType word_id) {
    DisplayWord const word{display_words::GetDisplayWord(word_id)};
    uint8_t lit{0u};

    for (uint8_t letter{0u}; letter < word.GetLength(); letter++) {
      if (Display::GetInstance().GetPixel(static_cast<uint8_t>(word.GetColumn() + letter),
                                          word.GetRow())) {
        lit++;
      }
    }
    return lit;
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_DISPLAY_DISPLAYFIXTURE_H_
