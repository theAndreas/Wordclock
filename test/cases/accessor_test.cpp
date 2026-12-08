// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What an accessor answers for an index that is not there, now that each one has a single form.

#include <gtest/gtest.h>

#include "Display.h"
#include "Display/display_characters.h"
#include "Display/display_words.h"
#include "FontChar.h"
#include "FontSprite5x8.h"
#include "Pixels.h"
#include "test/check.h"
#include "utl/bit.h"
#include "utl/index_error.h"
#include "utl/result.h"

/*
 * Every reader used to come in two forms, and the second one trusted its caller: it read
 * the buffer or the table at whatever index it was handed. That is what these cases exist
 * for. There is one form of each now, it checks, and what it answers for an index that is
 * not there is written down here rather than left to whatever sits past the end.
 *
 * An unlit pixel, a null character and a word of zero length are the answers, because none
 * of them can be mistaken for something that is on the display.
 */
TEST(AccessorTest, ReadingPastTheEndIsEmpty) {
  Pixels const& pixels{Pixels::GetInstance()};
  constexpr byte kPastTheStrip{PIXELS_NUMBER_OF_PIXELS};

  Pixels::PixelType const unlit{pixels.GetPixel(kPastTheStrip)};
  EXPECT_TRUE((unlit.GetRed() == 0u) && (unlit.GetGreen() == 0u) && (unlit.GetBlue() == 0u))
      << "a pixel past the strip must read as unlit";

  // The dimmed form goes through the same reader, so it inherits the check rather than
  // having one of its own - and a dimmed black is still black.
  Pixels::PixelType const unlit_output{pixels.GetOutputPixel(kPastTheStrip)};
  EXPECT_TRUE((unlit_output.GetRed() == 0u) && (unlit_output.GetGreen() == 0u) &&
              (unlit_output.GetBlue() == 0u))
      << "and so must the dimmed copy of it";

  EXPECT_TRUE(pixels.GetPixelAt(kPastTheStrip).status() == utl::IndexError::kOutOfRange)
      << "the checked form must still refuse it, as out of range";

  Display const& display{Display::GetInstance()};
  EXPECT_TRUE(!display.GetPixel(DISPLAY_NUMBER_OF_PIXELS))
      << "a display pixel past the last one must read as dark";
  EXPECT_TRUE(!display.GetPixel(DISPLAY_NUMBER_OF_COLUMNS, 0u))
      << "and so must a column past the last one";

  EXPECT_TRUE(display_characters::GetCharacter(DISPLAY_CHARACTERS_NUMBER_OF_CHARACTERS) ==
              display_characters::kNoCharacter)
      << "an index past the letter table must read as no character";
  EXPECT_TRUE(display_characters::GetCharacter(DISPLAY_CHARACTERS_NUMBER_OF_COLUMNS, 0u) ==
              display_characters::kNoCharacter)
      << "and so must a column past the plate";

  EXPECT_TRUE(
      display_words::GetDisplayWord(display_words::WordIdType::kNumberOfWords).GetLength() == 0u)
      << "a word that is not in the table must have no length";
  EXPECT_TRUE(display_words::GetDisplayWordLength(display_words::WordIdType::kNumberOfWords) == 0u)
      << "which is what the length on its own answers too";
}

/*
 * The writers lost their second form entirely: what is left answers, and a caller with
 * nothing to do with the answer ignores it. So the check is no longer something a caller
 * opts into by picking a name, and an index past the end changes nothing.
 */
TEST(AccessorTest, WritingPastTheEndIsRefused) {
  Display& display{Display::GetInstance()};

  display.Clear();
  PixelBufferType const before{ReadPixels()};

  EXPECT_TRUE(Pixels::GetInstance().SetPixel(PIXELS_NUMBER_OF_PIXELS,
                                             Pixels::PixelType(255u, 255u, 255u)) ==
              utl::IndexError::kOutOfRange)
      << "a pixel past the strip must be refused as out of range";
  EXPECT_TRUE(Pixels::GetInstance().ClearPixel(PIXELS_NUMBER_OF_PIXELS) ==
              utl::IndexError::kOutOfRange)
      << "and so must clearing one";
  EXPECT_TRUE(display.SetPixel(DISPLAY_NUMBER_OF_PIXELS) == utl::IndexError::kOutOfRange)
      << "a display pixel past the last one must be refused";
  EXPECT_TRUE(display.SetPixel(DISPLAY_NUMBER_OF_COLUMNS, 0u) == utl::IndexError::kOutOfRange)
      << "and so must a column past the last one";
  EXPECT_TRUE(display.SetWord(display_words::WordIdType::kNumberOfWords) ==
              utl::IndexError::kOutOfRange)
      << "a word that is not in the table must be refused";

  EXPECT_TRUE(ArePixelsEqual(before, ReadPixels()))
      << "none of the refused writes may reach the strip";
}

/*
 * A glyph's row and column, read the checked way: a row or column past the glyph is refused
 * with the index error, so a caller cannot miss that it read nothing. The unchecked row reads
 * the same bytes, for the text that walks the rows up to the font's height.
 */
TEST(AccessorTest, GlyphAccessorsRefusePastTheGlyph) {
  using Glyph = FontCharHorizontal<uint16_t, 3u>;
  Glyph const rows{2u, {0b11u, 0b01u, 0b10u}};
  utl::Result<uint16_t> const row{rows.GetRowAt(0u)};

  EXPECT_TRUE(row.IsOk() && (row.value() == 0b11u)) << "a row of the glyph must read back";
  EXPECT_TRUE(rows.GetRowAt(3u).status() == utl::IndexError::kOutOfRange)
      << "a row past the glyph must be refused as out of range";
  EXPECT_TRUE((Glyph::GetNumberOfRows() == 3u) && (rows.GetRow(2u) == 0b10u))
      << "the unchecked row must read the same as the checked one";

  FontCharVertical<uint16_t, 3u> const columns{2u, {0b11u, 0b01u, 0b10u}};
  utl::Result<uint16_t> const column{columns.GetColumn(2u)};

  EXPECT_TRUE(column.IsOk() && (column.value() == 0b10u)) << "a column of the glyph must read back";
  EXPECT_TRUE(columns.GetColumn(3u).status() == utl::IndexError::kOutOfRange)
      << "a column past the glyph must be refused as out of range";
}

/*
 * The readers whose checked form nothing in the firmware calls: the four of a word,
 * the width of a glyph, and a row or a column of the grid, whose forms nothing calls at all.
 * They are kept as the rest of the pairs are, so they are compiled and run here - over the
 * whole table where there is one, so that a form reading the wrong field of one entry shows.
 */
TEST(AccessorTest, WordAccessorsCheckBothWays) {
  for (byte id{0u}; id < display_words::kNumberOfWords; id++) {
    auto const word_id{static_cast<display_words::WordIdType>(id)};
    DisplayWord const expected{display_words::GetDisplayWord(word_id)};
    utl::Result<DisplayWord> const word{display_words::GetDisplayWordAt(word_id)};
    utl::Result<byte> const length{display_words::GetDisplayWordLengthAt(word_id)};
    utl::Result<byte> const column{display_words::GetDisplayWordColumnAt(word_id)};
    utl::Result<byte> const row{display_words::GetDisplayWordRowAt(word_id)};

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

  // One entry by hand, so that two forms reading the same wrong field cannot agree their way
  // through: ES is the first word of the plate, two letters from its corner.
  utl::Result<DisplayWord> const es{
      display_words::GetDisplayWordAt(display_words::WordIdType::kEs)};
  EXPECT_TRUE(es.IsOk() && (es.value().GetColumn() == 0u) && (es.value().GetRow() == 0u) &&
              (es.value().GetLength() == 2u))
      << "ES must stand at the top left, two letters long";

  constexpr display_words::WordIdType kNotAWord{display_words::WordIdType::kNumberOfWords};
  EXPECT_TRUE(display_words::GetDisplayWordLengthAt(kNotAWord).status() ==
              utl::IndexError::kOutOfRange)
      << "a word that is not in the table must be refused as out of range, for its length";
  EXPECT_TRUE(display_words::GetDisplayWordColumnAt(kNotAWord).status() ==
              utl::IndexError::kOutOfRange)
      << "and the column";
  EXPECT_TRUE(display_words::GetDisplayWordRowAt(kNotAWord).status() ==
              utl::IndexError::kOutOfRange)
      << "and the row";
  EXPECT_TRUE(display_words::GetDisplayWordAt(kNotAWord).status() == utl::IndexError::kOutOfRange)
      << "and the word";
}

TEST(AccessorTest, FontRefusesAGlyphPastTheTable) {
  FontSprite5x8::FontCharType glyph;

  for (byte index{0u}; index < FontSprite5x8::kTableSize; index++) {
    EXPECT_TRUE(FontSprite5x8::GetChar(index, glyph).IsOk())
        << "every glyph of the table must read back";
  }

  // The space is 3 columns wide; a refused read must leave it standing.
  EXPECT_TRUE(FontSprite5x8::GetChar(0u, glyph).IsOk() && (glyph.GetWidth() == 3u))
      << "the first glyph must be the space";
  EXPECT_TRUE(
      (FontSprite5x8::GetChar(FontSprite5x8::kTableSize, glyph) == utl::IndexError::kOutOfRange) &&
      (glyph.GetWidth() == 3u))
      << "a glyph past the table must be refused as out of range, the glyph left as it was";
}

TEST(AccessorTest, GridRowsAndColumnsReadTheLitPixels) {
  Display& display{Display::GetInstance()};
  constexpr byte kLastColumn{DISPLAY_NUMBER_OF_COLUMNS - 1u};
  constexpr byte kLastRow{DISPLAY_NUMBER_OF_ROWS - 1u};

  // Three pixels of the top row, the corners among them, and the bottom of column 3: what
  // both bit orders have to come out of.
  display.Clear();
  display.SetPixel(0u, 0u);
  display.SetPixel(3u, 0u);
  display.SetPixel(kLastColumn, 0u);
  display.SetPixel(3u, kLastRow);

  using LineBits = utl::Bit<uint16_t>;
  Display::PixelRowType const top_row{
      LineBits::Combine(LineBits::ToMask(0u), LineBits::ToMask(3u), LineBits::ToMask(kLastColumn))};
  Display::PixelColumnType const column_3{
      LineBits::Combine(LineBits::ToMask(0u), LineBits::ToMask(kLastRow))};

  EXPECT_TRUE(display.GetPixelRow(0u) == top_row) << "a row must read bit n for column n";
  EXPECT_TRUE(display.GetPixelRow(1u) == 0u) << "and an empty row as none";
  EXPECT_TRUE(display.GetPixelColumn(3u) == column_3) << "a column must read bit n for row n";
  EXPECT_TRUE(display.GetPixelColumn(kLastColumn) == 1u) << "and the last column its one pixel";

  // The checked form answers what the unchecked one does, and refuses what lies off the grid.
  utl::Result<Display::PixelRowType> const row{display.GetPixelRowAt(0u)};
  EXPECT_TRUE(row.IsOk() && (row.value() == top_row)) << "the checked form must read the same row";
  utl::Result<Display::PixelColumnType> const column{display.GetPixelColumnAt(3u)};
  EXPECT_TRUE(column.IsOk() && (column.value() == column_3)) << "and the same column";

  EXPECT_TRUE(display.GetPixelRowAt(DISPLAY_NUMBER_OF_ROWS).status() ==
              utl::IndexError::kOutOfRange)
      << "a row off the grid must be refused as out of range";
  EXPECT_TRUE(display.GetPixelRow(DISPLAY_NUMBER_OF_ROWS) == 0u) << "and answered as dark";
  EXPECT_TRUE(display.GetPixelColumnAt(DISPLAY_NUMBER_OF_COLUMNS).status() ==
              utl::IndexError::kOutOfRange)
      << "a column off the grid must be refused as out of range";
  EXPECT_TRUE(display.GetPixelColumn(DISPLAY_NUMBER_OF_COLUMNS) == 0u) << "and answered as dark";

  display.Clear();
}
