// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The table of the words on the plate, read both ways, and what it answers for a word not in it.

#include "Display/display_words.h"

#include <gtest/gtest.h>

#include "Display.h"
#include "test/support/printers.h"
#include "utl/index_error.h"
#include "utl/result.h"
#include "utl/utility.h"

namespace {

/*!
 * Test that both forms of the four readers of a word, whose checked form nothing in the firmware
 * calls, agree on every word of the table, and on ES by hand. They are kept as the rest of the
 * pairs are, so they are compiled and run here - over the whole table, so that a form reading the
 * wrong field of one entry shows - and against one entry by hand, so that two forms reading the
 * same wrong field cannot agree their way through.
 */
TEST(DisplayWordsTest, ReadsEveryWordAlikeBothWays) {
  for (uint8_t id{0u}; id < display_words::kNumberOfWords; id++) {
    auto const word_id{static_cast<display_words::WordIdType>(id)};
    DisplayWord const expected{display_words::GetDisplayWord(word_id)};
    utl::Result<DisplayWord> const word{display_words::GetDisplayWordAt(word_id)};
    utl::Result<uint8_t> const length{display_words::GetDisplayWordLengthAt(word_id)};
    utl::Result<uint8_t> const column{display_words::GetDisplayWordColumnAt(word_id)};
    utl::Result<uint8_t> const row{display_words::GetDisplayWordRowAt(word_id)};

    EXPECT_TRUE(word.IsOk() && (word.value().GetColumn() == expected.GetColumn()) &&
                (word.value().GetRow() == expected.GetRow()) &&
                (word.value().GetLength() == expected.GetLength()))
        << "both forms of a word must agree on every word of the table";
    EXPECT_TRUE(length.IsOk() && (length.value() == display_words::GetDisplayWordLength(word_id)))
        << "and so must both forms of its length";
    EXPECT_TRUE(column.IsOk() && (column.value() == display_words::GetDisplayWordColumn(word_id)))
        << "of its column";
    EXPECT_TRUE(row.IsOk() && (row.value() == display_words::GetDisplayWordRow(word_id)))
        << "and of its row";
  }

  // ES is the first word of the plate, two letters from its corner.
  utl::Result<DisplayWord> const es{
      display_words::GetDisplayWordAt(display_words::WordIdType::kEs)};
  EXPECT_TRUE(es.IsOk() && (es.value().GetColumn() == 0u) && (es.value().GetRow() == 0u) &&
              (es.value().GetLength() == 2u))
      << "ES must stand at the top left, two letters long";
}

/*!
 * Test that a word that is not in the table is answered by the plain forms as a word of no length,
 * which cannot be mistaken for one on the display, and refused by the checked forms as out of
 * range.
 */
TEST(DisplayWordsTest, RefusesAWordNotInTheTable) {
  constexpr display_words::WordIdType kNotAWord{display_words::WordIdType::kNumberOfWords};

  EXPECT_EQ(display_words::GetDisplayWord(kNotAWord).GetLength(), 0u)
      << "a word that is not in the table must have no length";
  EXPECT_EQ(display_words::GetDisplayWordLength(kNotAWord), 0u)
      << "which is what the length on its own answers too";
  EXPECT_EQ(display_words::GetDisplayWordLengthAt(kNotAWord).status(), utl::IndexError::kOutOfRange)
      << "a word that is not in the table must be refused as out of range, for its length";
  EXPECT_EQ(display_words::GetDisplayWordColumnAt(kNotAWord).status(), utl::IndexError::kOutOfRange)
      << "and the column";
  EXPECT_EQ(display_words::GetDisplayWordRowAt(kNotAWord).status(), utl::IndexError::kOutOfRange)
      << "and the row";
  EXPECT_EQ(display_words::GetDisplayWordAt(kNotAWord).status(), utl::IndexError::kOutOfRange)
      << "and the word";
}

/*!
 * Test that every letter of every word of the table lies on the grid: the display's `SetWord()` and
 * `ClearWord()` write its letters without asking whether each lies on the grid, and this is what
 * lets them.
 */
TEST(DisplayWordsTest, PlacesEveryWordOnTheGrid) {
  for (uint8_t id{utl::to_underlying(display_words::WordIdType::kEs)};
       id < display_words::kNumberOfWords; id++) {
    DisplayWord const word{
        display_words::GetDisplayWord(static_cast<display_words::WordIdType>(id))};
    EXPECT_TRUE((word.GetRow() < DISPLAY_NUMBER_OF_ROWS) &&
                ((word.GetColumn() + word.GetLength()) <= DISPLAY_NUMBER_OF_COLUMNS))
        << "every letter of every word must lie on the grid";
  }
}

}  // namespace
