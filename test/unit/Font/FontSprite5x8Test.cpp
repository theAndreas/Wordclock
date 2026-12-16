// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The glyphs of the 5x8 font, and what it answers for one past its table.

#include "FontSprite5x8.h"

#include <gtest/gtest.h>

#include "test/support/printers.h"
#include "utl/index_error.h"

namespace {

/*!
 * Test that every glyph of the table reads back, as a refused read could hide a short table.
 */
TEST(FontSprite5x8Test, ReadsEveryGlyphOfItsTable) {
  FontSprite5x8::FontCharType glyph;

  for (uint8_t index{0u}; index < FontSprite5x8::kTableSize; index++) {
    EXPECT_TRUE(FontSprite5x8::GetChar(index, glyph).IsOk())
        << "every glyph of the table must read back";
  }
}

/*!
 * Test that a glyph past the table is refused as out of range, with the glyph read before left
 * standing: the space, 3 columns wide.
 */
TEST(FontSprite5x8Test, RefusesAGlyphPastTheTable) {
  FontSprite5x8::FontCharType glyph;

  EXPECT_TRUE(FontSprite5x8::GetChar(0u, glyph).IsOk() && (glyph.GetWidth() == 3u))
      << "the first glyph must be the space";
  EXPECT_TRUE(
      (FontSprite5x8::GetChar(FontSprite5x8::kTableSize, glyph) == utl::IndexError::kOutOfRange) &&
      (glyph.GetWidth() == 3u))
      << "a glyph past the table must be refused as out of range, the glyph left as it was";
}

}  // namespace
