// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the display writes to the pixels and reads back: switching, toggles, colour, words, rows
// and columns.

#include "Display.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include "Clock.h"
#include "Display/display_words.h"
#include "Pixels.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Display/DisplayFixture.h"
#include "test/support/printers.h"
#include "utl/bit.h"
#include "utl/index_error.h"
#include "utl/result.h"

namespace {

/*!
 * Test that switching the display off and on again darkens and lights it where it happens: at the
 * output rather than in the buffer. `Disable()` leaves every colour in the buffer where it was and
 * takes the brightness to zero, so a check on the buffer alone would call a dark clock lit.
 *
 * - On at a brightness of 120, a clock face shown: something lit at the output.
 * - Disable: nothing lit at the output, the buffer as it was.
 * - Enable: lit again, at the brightness of 120 rather than full.
 */
TEST_F(DisplayTest, SwitchesOffAndOnAgainAtTheOutput) {
  Display& display{Display::GetInstance()};

  // Switched on first rather than assumed on: the flicker animation leaves it off, and
  // until this test there was nothing that could notice.
  StartFromADefaultDisplay();
  display.SetBrightness(120u);
  EXPECT_TRUE(Clock::GetInstance().SetTime(10u, 5u).IsOk()) << "test clock time must be accepted";
  EXPECT_TRUE(display.Show().IsOk()) << "the clock face must reach the strip";
  EXPECT_TRUE(IsAnyOutputPixelLit()) << "a display that is on must put something out";

  PixelBufferType const lit{ReadPixels()};

  display.Disable();
  EXPECT_FALSE(IsAnyOutputPixelLit()) << "a display that is off must put nothing out";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), lit))
      << "and must leave the buffer alone, so switching back on needs no redraw";

  display.Enable();
  EXPECT_TRUE(IsAnyOutputPixelLit()) << "switching back on must put something out again";
  EXPECT_EQ(display.GetBrightness(), 120u)
      << "and must come back on the brightness that was set, not on full";
}

/*!
 * Test that a toggle takes the display one further from the state it is in, whoever set it, which
 * for a switch means the other one. The toggle is the whole of what a button on the case can
 * send, so it has to agree with the enable and disable a phone sends - a toggle that only tracked
 * its own calls would drift apart from ids 3 and 4 the first time both were used.
 *
 * - Enable, then toggle: off, at the strip as well as in the flag.
 * - Toggle again: on, something lit.
 * - Disable, then toggle: on, something lit.
 */
TEST_F(DisplayTest, TogglesFromTheStateItIsIn) {
  Display& display{Display::GetInstance()};
  uint8_t const brightness_before{display.GetBrightness()};

  StartFromADefaultDisplay();
  display.SetBrightness(120u);
  EXPECT_TRUE(Clock::GetInstance().SetTime(10u, 5u).IsOk()) << "test clock time must be accepted";
  display.Show();
  EXPECT_TRUE(display.IsEnabled()) << "a display that was enabled must say so";

  display.Toggle();
  EXPECT_FALSE(display.IsEnabled()) << "a toggle must switch an enabled display off";
  EXPECT_FALSE(IsAnyOutputPixelLit()) << "and must reach the strip, not only the flag";

  display.Toggle();
  EXPECT_TRUE(display.IsEnabled()) << "a second toggle must switch it back on";
  EXPECT_TRUE(IsAnyOutputPixelLit()) << "and must put something out again";

  /* The other direction: a phone switching it off, a knob switching it back on. */
  display.Disable();
  EXPECT_FALSE(display.IsEnabled()) << "disable must be visible to the toggle too";
  display.Toggle();
  EXPECT_TRUE(display.IsEnabled() && IsAnyOutputPixelLit())
      << "a toggle after a disable must switch the display on";

  display.SetBrightness(brightness_before);
}

/*!
 * Test that a toggle turns round each of the two brightness settings that are a yes or a no, for a
 * control that cannot read them. Both go through the setters that apply what they set, so this also
 * says that a toggle does not need a task to take effect.
 *
 * - The automatic, off: a toggle switches it on, the next one off again.
 * - The gamma correction, off: the same.
 */
TEST_F(DisplayTest, InvertsABrightnessSwitchOnAToggle) {
  Display& display{Display::GetInstance()};

  display.SetBrightnessUseAutomatic(false);
  display.ToggleBrightnessAutomatic();
  EXPECT_TRUE(display.GetBrightnessUseAutomatic()) << "a toggle must switch the automatic on";
  display.ToggleBrightnessAutomatic();
  EXPECT_FALSE(display.GetBrightnessUseAutomatic()) << "and the next one must switch it off again";

  display.SetBrightnessUseGammaCorrection(false);
  display.ToggleBrightnessGammaCorrection();
  EXPECT_TRUE(display.GetBrightnessUseGammaCorrection())
      << "a toggle must switch the gamma correction on";
  display.ToggleBrightnessGammaCorrection();
  EXPECT_FALSE(display.GetBrightnessUseGammaCorrection())
      << "and the next one must switch it off again";
}

/*!
 * Test that a colour change reaches the strip, which is what the colour reset needs to be worth
 * having, and what it did not have. The pixels carry the colour already dimmed by the brightness,
 * and that dimmed copy used to be recomputed only when the brightness moved - so every colour
 * change, the reset and the six increment procedures alike, stayed invisible until something else
 * happened to touch the brightness. A redraw did not help: it wrote the same stale copy.
 *
 * - White at a brightness of 200, a clock face drawn: some letters lit.
 * - Red, with no brightness change: the lit letters change, with nothing but the rounding left in
 *   green and blue.
 * - The colour reset: white again, on the strip and in all three channels of the setting.
 */
TEST_F(DisplayTest, SendsAColourChangeToTheStrip) {
  Display& display{Display::GetInstance()};
  uint8_t const brightness_before{display.GetBrightness()};

  display.Enable();
  display.SetBrightness(200u);
  display.ResetColor();
  PixelBufferType const white{DrawClockFace(10u, 5u)};
  EXPECT_TRUE(IsAnyPixelLit(white)) << "a clock face must light some letters to compare";

  /* No brightness change anywhere between here and the check, which is the whole point. */
  display.SetColor(255u, 0u, 0u);
  EXPECT_FALSE(ArePixelsEqual(ReadPixels(), white))
      << "a colour change must reach the letters that are already lit";

  // Red, and the other two channels as far down as they go: DisplayColor's dimming
  // rounds a channel up to one rather than to nothing, so "off" is a one here.
  PixelBufferType const red{ReadPixels()};
  bool any_lit_pixel_is_red{false};
  bool every_lit_pixel_is_red{true};
  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    if (red[index].GetRed() <= 1u) {
      continue;
    }

    any_lit_pixel_is_red = true;
    if ((red[index].GetGreen() > 1u) || (red[index].GetBlue() > 1u)) {
      every_lit_pixel_is_red = false;
    }
  }
  EXPECT_TRUE(any_lit_pixel_is_red && every_lit_pixel_is_red)
      << "a red display must have nothing but the rounding left in the other two channels";

  display.ResetColor();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), white))
      << "the colour reset must put white back, on the strip and not only in the setting";
  EXPECT_TRUE((display.GetColorRed() == 255u) && (display.GetColorGreen() == 255u) &&
              (display.GetColorBlue() == 255u))
      << "and must reach all three channels";

  display.SetBrightness(brightness_before);
}

/*!
 * Test that a word is cleared alone and all words together, while a letter of no word stays lit.
 * Nothing in the firmware calls either: they are kept, as the rest of the display's interface is,
 * so they are run here.
 *
 * - ES, IST and the first letter of no word lit.
 * - Clear ES: every letter of it dark, IST whole.
 * - Clear a word past the table, and no word: the first refused, nothing turned off.
 * - Clear all words: IST dark, the letter of no word still lit.
 */
TEST_F(DisplayTest, ClearsOneWordOrAll) {
  Display& display{Display::GetInstance()};

  // A letter that belongs to no word, the first one there is.
  uint8_t stray_column{0u};
  uint8_t stray_row{0u};
  while (IsPixelOfAWord(stray_column, stray_row)) {
    if (++stray_column == DISPLAY_NUMBER_OF_COLUMNS) {
      stray_column = 0u;
      stray_row++;
    }
  }
  EXPECT_LT(stray_row, DISPLAY_NUMBER_OF_ROWS) << "the plate must have a letter that is in no word";

  display.Clear();
  display.SetWord(display_words::WordIdType::kEs);
  display.SetWord(display_words::WordIdType::kIst);
  display.SetPixel(stray_column, stray_row);

  EXPECT_TRUE(display.ClearWord(display_words::WordIdType::kEs).IsOk()) << "a word must be cleared";
  EXPECT_EQ(LitLettersOf(display_words::WordIdType::kEs), 0u) << "every letter of it";
  EXPECT_EQ(LitLettersOf(display_words::WordIdType::kIst),
            display_words::GetDisplayWordLength(display_words::WordIdType::kIst))
      << "and nothing of the word beside it";

  PixelBufferType const before{ReadPixels()};
  EXPECT_EQ(display.ClearWord(display_words::WordIdType::kNumberOfWords),
            utl::IndexError::kOutOfRange)
      << "a word not in the table must be refused";
  EXPECT_TRUE(display.ClearWord(display_words::WordIdType::kNone).IsOk())
      << "and no word cleared as nothing";
  EXPECT_TRUE(ArePixelsEqual(before, ReadPixels())) << "neither of them turning anything off";

  display.ClearWords();
  EXPECT_EQ(LitLettersOf(display_words::WordIdType::kIst), 0u) << "the one left among them";
  EXPECT_TRUE(display.GetPixel(stray_column, stray_row)) << "while a letter of no word stays lit";

  display.Clear();
}

/*!
 * Test that a row and a column are written whole, lit where their bits are set and dark elsewhere,
 * with a pixel beside each that the write must leave alone. Nothing in the firmware calls either.
 *
 * - A row written over a pixel its bits leave dark: that pixel dark, the bits above the grid
 *   unread, the row above as it was.
 * - A column written: its bits read back, the columns beside it dark.
 * - A row and a column off the grid: refused, nothing written.
 */
TEST_F(DisplayTest, WritesARowAndAColumn) {
  Display& display{Display::GetInstance()};
  using LineBits = utl::Bit<uint16_t>;
  Display::PixelRowType const row_bits{
      LineBits::Combine(LineBits::ToMask(0u), LineBits::ToMask(5u),
                        LineBits::ToMask(DISPLAY_NUMBER_OF_COLUMNS - 1u))};
  Display::PixelColumnType const column_bits{
      LineBits::Combine(LineBits::ToMask(1u), LineBits::ToMask(DISPLAY_NUMBER_OF_ROWS - 1u))};

  // A pixel lit in the row that the bits leave dark, and one in the row above that is no
  // business of the write.
  display.Clear();
  display.SetPixel(2u, 3u);
  display.SetPixel(2u, 2u);

  EXPECT_TRUE(display.SetPixelRow(3u, LineBits::Combine(row_bits, 0xF800u)).IsOk())
      << "a row must be written";
  EXPECT_EQ(display.GetPixelRow(3u), row_bits)
      << "lit where its bits are set and dark elsewhere, the bits above the grid unread";
  EXPECT_TRUE(display.GetPixel(2u, 2u)) << "and the row above must be as it was";

  display.Clear();
  display.SetPixel(4u, 0u);
  EXPECT_TRUE(display.SetPixelColumn(4u, LineBits::Combine(column_bits, 0xFC00u)).IsOk())
      << "a column must be written";
  EXPECT_EQ(display.GetPixelColumn(4u), column_bits)
      << "lit where its bits are set and dark elsewhere";
  EXPECT_TRUE((display.GetPixelColumn(3u) == 0u) && (display.GetPixelColumn(5u) == 0u))
      << "and nothing beside it";

  PixelBufferType const before{ReadPixels()};
  EXPECT_EQ(display.SetPixelRow(DISPLAY_NUMBER_OF_ROWS, 0xFFFFu), utl::IndexError::kOutOfRange)
      << "a row off the grid must be refused";
  EXPECT_EQ(display.SetPixelColumn(DISPLAY_NUMBER_OF_COLUMNS, 0xFFFFu),
            utl::IndexError::kOutOfRange)
      << "and so must a column";
  EXPECT_TRUE(ArePixelsEqual(before, ReadPixels())) << "with nothing written";

  display.Clear();
}

/*!
 * Test that a pixel is toggled and read by its index, there and back, and that an index past the
 * last is refused as out of range.
 *
 * - Toggle a dark pixel: lit, and read back as lit by its index.
 * - Toggle it again: dark, and read back as dark.
 * - Toggle and read past the last pixel: refused as out of range, nothing toggled.
 */
TEST_F(DisplayTest, TogglesAndReadsAPixelByItsIndex) {
  Display& display{Display::GetInstance()};
  // Row 2, column 1: the index counts row by row.
  constexpr Display::IndexType kIndex{(2u * DISPLAY_NUMBER_OF_COLUMNS) + 1u};

  display.Clear();
  EXPECT_TRUE(display.TogglePixel(kIndex).IsOk() && display.GetPixel(1u, 2u))
      << "a dark pixel must toggle to lit";
  EXPECT_TRUE(display.GetPixelAt(kIndex).ValueOr(false)) << "and read back as lit by its index";
  EXPECT_TRUE(display.TogglePixel(kIndex).IsOk() && display.IsCleared())
      << "and toggle back to dark";
  utl::Result<Display::PixelValueType> const dark{display.GetPixelAt(kIndex)};
  EXPECT_TRUE(dark.IsOk() && !dark.value()) << "reading back as dark";

  EXPECT_TRUE((display.TogglePixel(DISPLAY_NUMBER_OF_PIXELS) == utl::IndexError::kOutOfRange) &&
              display.IsCleared())
      << "a pixel past the last one must be refused as out of range, nothing toggled";
  EXPECT_EQ(display.GetPixelAt(DISPLAY_NUMBER_OF_PIXELS).status(), utl::IndexError::kOutOfRange)
      << "and refused as out of range when read";
}

/*!
 * Test that `Init()` turns off a word that was lit and leaves the display initialised.
 */
TEST_F(DisplayTest, TurnsEveryPixelOffOnInit) {
  Display& display{Display::GetInstance()};

  display.SetWord(display_words::WordIdType::kEs);
  display.Init();
  EXPECT_TRUE(display.IsCleared()) << "the display must be dark after Init()";
  EXPECT_EQ(display.GetState(), Display::StateType::kInit) << "and initialised";
}

/*!
 * Test that a pixel past the grid and a column past the last one read as dark. Every reader used to
 * come in two forms, and the second one read the buffer at whatever index it was handed. There is
 * one form of each now, and it checks.
 */
TEST_F(DisplayTest, ReadsAPixelPastTheGridAsDark) {
  Display const& display{Display::GetInstance()};

  EXPECT_FALSE(display.GetPixel(DISPLAY_NUMBER_OF_PIXELS))
      << "a display pixel past the last one must read as dark";
  EXPECT_FALSE(display.GetPixel(DISPLAY_NUMBER_OF_COLUMNS, 0u))
      << "and so must a column past the last one";
}

/*!
 * Test that a write past the grid, of a pixel, of a column or of a word not in the table, is
 * refused as out of range and changes nothing. The writers lost their second form entirely: what is
 * left answers, and a caller with nothing to do with the answer ignores it.
 */
TEST_F(DisplayTest, RefusesAWritePastTheGrid) {
  Display& display{Display::GetInstance()};

  display.Clear();
  PixelBufferType const before{ReadPixels()};

  EXPECT_EQ(display.SetPixel(DISPLAY_NUMBER_OF_PIXELS), utl::IndexError::kOutOfRange)
      << "a display pixel past the last one must be refused";
  EXPECT_EQ(display.SetPixel(DISPLAY_NUMBER_OF_COLUMNS, 0u), utl::IndexError::kOutOfRange)
      << "and so must a column past the last one";
  EXPECT_EQ(display.SetWord(display_words::WordIdType::kNumberOfWords),
            utl::IndexError::kOutOfRange)
      << "a word that is not in the table must be refused";
  EXPECT_TRUE(ArePixelsEqual(before, ReadPixels()))
      << "none of the refused writes may reach the strip";
}

/*!
 * Test that the lit pixels of a row and of a column read back as bits, in both bit orders, and that
 * a row and a column off the grid are refused by the checked form and read as dark by the other.
 *
 * - Three pixels of the top row and the bottom of column 3 lit: bit n for column n in the row, bit
 *   n for row n in the column, an empty row as none.
 * - The checked forms: the same row and column.
 * - A row and a column off the grid: refused as out of range, and dark unchecked.
 */
TEST_F(DisplayTest, ReadsTheLitPixelsOfARowAndAColumn) {
  Display& display{Display::GetInstance()};
  constexpr uint8_t kLastColumn{DISPLAY_NUMBER_OF_COLUMNS - 1u};
  constexpr uint8_t kLastRow{DISPLAY_NUMBER_OF_ROWS - 1u};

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

  EXPECT_EQ(display.GetPixelRow(0u), top_row) << "a row must read bit n for column n";
  EXPECT_EQ(display.GetPixelRow(1u), 0u) << "and an empty row as none";
  EXPECT_EQ(display.GetPixelColumn(3u), column_3) << "a column must read bit n for row n";
  EXPECT_EQ(display.GetPixelColumn(kLastColumn), 1u) << "and the last column its one pixel";

  // The checked form answers what the unchecked one does, and refuses what lies off the grid.
  utl::Result<Display::PixelRowType> const row{display.GetPixelRowAt(0u)};
  EXPECT_TRUE(row.IsOk() && (row.value() == top_row)) << "the checked form must read the same row";
  utl::Result<Display::PixelColumnType> const column{display.GetPixelColumnAt(3u)};
  EXPECT_TRUE(column.IsOk() && (column.value() == column_3)) << "and the same column";

  EXPECT_EQ(display.GetPixelRowAt(DISPLAY_NUMBER_OF_ROWS).status(), utl::IndexError::kOutOfRange)
      << "a row off the grid must be refused as out of range";
  EXPECT_EQ(display.GetPixelRow(DISPLAY_NUMBER_OF_ROWS), 0u) << "and answered as dark";
  EXPECT_EQ(display.GetPixelColumnAt(DISPLAY_NUMBER_OF_COLUMNS).status(),
            utl::IndexError::kOutOfRange)
      << "a column off the grid must be refused as out of range";
  EXPECT_EQ(display.GetPixelColumn(DISPLAY_NUMBER_OF_COLUMNS), 0u) << "and answered as dark";

  display.Clear();
}

/*!
 * Test that a pixel in a colour of its own is dimmed to the brightness of the display, keeps its
 * colour when that of the display changes, and that Clear() ends it: what is lit afterwards follows
 * the display again.
 */
TEST_F(DisplayTest, KeepsAPixelInItsOwnColour) {
  StartFromADefaultDisplay();
  Display& display{Display::GetInstance()};
  Pixels const& pixels{Pixels::GetInstance()};
  uint8_t const index{Display::ColumnAndRowToIndex(3u, 2u)};

  EXPECT_TRUE(display.SetPixel(3u, 2u).IsOk()) << "on the grid";
  uint8_t const red_of_white{pixels.GetPixel(index).GetRed()};
  EXPECT_TRUE(display.SetPixelInColor(3u, 2u, Pixel(255u, 0u, 0u)).IsOk()) << "on the grid";
  EXPECT_EQ(pixels.GetPixel(index).GetRed(), red_of_white) << "dimmed as the display's colour is";
  EXPECT_EQ(pixels.GetPixel(index).GetBlue(), 0u) << "and red alone";

  display.SetColor(0u, 0u, 255u);
  EXPECT_EQ(pixels.GetPixel(index).GetRed(), red_of_white) << "the display's colour is not its own";
  EXPECT_EQ(pixels.GetPixel(index).GetBlue(), 0u) << "and must not be written over it";

  display.Clear();
  EXPECT_TRUE(display.SetPixel(3u, 2u).IsOk()) << "on the grid";
  display.SetColor(0u, 255u, 0u);
  EXPECT_GT(pixels.GetPixel(index).GetGreen(), 0u) << "cleared, it follows the display again";

  EXPECT_EQ(display.SetPixelInColor(DISPLAY_NUMBER_OF_COLUMNS, 0u, Pixel(255u, 0u, 0u)),
            utl::IndexError::kOutOfRange)
      << "a column off the grid must be refused";
  StartFromADefaultDisplay();
}

}  // namespace
