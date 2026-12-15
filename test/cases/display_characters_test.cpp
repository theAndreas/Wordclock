// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the letter table of the plate answers for an index past it.

#include "Display/display_characters.h"

#include <gtest/gtest.h>

#include "test/support/printers.h"

namespace {

/*
 * Tests an index past the table and a column past the plate, which read as no character: a null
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
