// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/Effects/AnimationReadingTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONREADINGFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONREADINGFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>
#include <vector>

#include "Display.h"
#include "test/support/clock_face.h"

// The display read as which pixels are lit, and a face read as its words in reading order.
class AnimationReadingTest : public testing::Test {
 protected:
  using LitType = std::array<bool, DISPLAY_NUMBER_OF_LEDS>;

  // A word on the display: the pixel it starts at and its letters.
  struct WordType {
    uint8_t start;
    uint8_t length;
  };

  // Which pixels of `pixels` are lit.
  static LitType ToLit(PixelBufferType const& pixels) {
    LitType lit{};
    for (uint8_t index{0u}; index < DISPLAY_NUMBER_OF_LEDS; index++) {
      lit[index] = IsPixelLit(pixels, index);
    }
    return lit;
  }

  // The words of `lit` from the top left, a row after the other. No two words of a time touch
  // in a row, so each run of lit pixels in a row is a word.
  static std::vector<WordType> ReadingOrder(LitType const& lit) {
    std::vector<WordType> words{};
    for (uint8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
      for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
        uint8_t const index{Display::ColumnAndRowToIndex(column, row)};
        bool const starts{lit[index] && ((column == 0u) || !lit[index - 1u])};
        if (starts) {
          words.push_back(WordType{index, 0u});
        }
        if (lit[index]) {
          words.back().length++;
        }
      }
    }
    return words;
  }

  // `lit` with the pixels of `word` set to `value`.
  static void Write(LitType& lit, WordType const& word, bool value) {
    for (uint8_t offset{0u}; offset < word.length; offset++) {
      lit[word.start + offset] = value;
    }
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONREADINGFIXTURE_H_
