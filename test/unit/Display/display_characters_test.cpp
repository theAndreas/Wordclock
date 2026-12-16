// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The letter table of the plate: that its lookups agree, and what it answers past its end.

#include "Display/display_characters.h"

#include <gtest/gtest.h>

#include "test/support/printers.h"
#include "utl/index_error.h"
#include "utl/result.h"

namespace {

/*!
 * Test that the four entry points of the letter table agree on every position, which until now they
 * did not: two of them indexed the table transposed, which for the last column read past its end.
 * Nothing called any of them, so the simulator kept a second copy of the letters instead - which is
 * the duplication this pins down as unnecessary.
 *
 * - The first, the third and the last letter of the first row, and the last letter of all: the same
 *   by index and by column and row.
 * - Every position: the same letter both ways, and its index back from its column and row.
 * - A column and an index past the last: refused as out of range by the checked form.
 */
TEST(DisplayCharactersTest, ReadsEveryLetterAlikeByIndexAndByColumnAndRow) {
  /* First row is "ESKISTLF" then U with an umlaut, "NF". */
  EXPECT_EQ(display_characters::GetCharacter(0u), 'E')
      << "index 0 must be the first letter of the first row";
  EXPECT_EQ(display_characters::GetCharacter(2u), 'K')
      << "index 2 must be the third letter of the first row";
  EXPECT_EQ(display_characters::GetCharacter(0u, 0u), 'E')
      << "column 0, row 0 must be the first letter";

  /* Column 10 is the one a transposed lookup read past the end of the table for. */
  EXPECT_EQ(display_characters::GetCharacter(10u, 0u), 'F')
      << "the last column of the first row must be reachable";
  EXPECT_EQ(display_characters::GetCharacter(10u), 'F')
      << "index 10 must be the last letter of the first row";

  /* Last row is "BSECHSFMUHR", so the very last letter is its R. */
  constexpr uint8_t kLastIndex{DISPLAY_CHARACTERS_NUMBER_OF_CHARACTERS - 1u};
  EXPECT_EQ(display_characters::GetCharacter(kLastIndex), 'R')
      << "the last index must be the last letter";
  EXPECT_EQ(display_characters::GetCharacter(DISPLAY_CHARACTERS_NUMBER_OF_COLUMNS - 1u,
                                             DISPLAY_CHARACTERS_NUMBER_OF_ROWS - 1u),
            'R')
      << "the last column of the last row must be the last letter";

  // Every position has to read the same whether it is asked for by index or by column
  // and row - that is what the two broken entry points disagreed on.
  bool all_agree{true};
  for (uint8_t index{0u}; index < DISPLAY_CHARACTERS_NUMBER_OF_CHARACTERS; index++) {
    uint8_t column{0u};
    uint8_t row{0u};
    display_characters::IndexToColumnAndRow(index, column, row);

    if (display_characters::GetCharacter(index) != display_characters::GetCharacter(column, row)) {
      all_agree = false;
    }
    if (display_characters::ColumnAndRowToIndex(column, row) != index) {
      all_agree = false;
    }
  }
  EXPECT_TRUE(all_agree) << "index and column/row lookups must agree on every position";

  EXPECT_EQ(display_characters::GetCharacterAt(DISPLAY_CHARACTERS_NUMBER_OF_COLUMNS, 0u).status(),
            utl::IndexError::kOutOfRange)
      << "a column past the last one must be rejected as out of range";
  EXPECT_EQ(display_characters::GetCharacterAt(DISPLAY_CHARACTERS_NUMBER_OF_CHARACTERS).status(),
            utl::IndexError::kOutOfRange)
      << "an index past the last one must be rejected as out of range";
}

/*!
 * Test that an index past the table and a column past the plate read as no character: a null
 * character cannot be mistaken for a letter on the display, where whatever sits past the table
 * could.
 */
TEST(DisplayCharactersTest, ReadsNoCharacterPastThePlate) {
  EXPECT_EQ(display_characters::GetCharacter(DISPLAY_CHARACTERS_NUMBER_OF_CHARACTERS),
            display_characters::kNoCharacter)
      << "an index past the letter table must read as no character";
  EXPECT_EQ(display_characters::GetCharacter(DISPLAY_CHARACTERS_NUMBER_OF_COLUMNS, 0u),
            display_characters::kNoCharacter)
      << "and so must a column past the plate";
}

}  // namespace
