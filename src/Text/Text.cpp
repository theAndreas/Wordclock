// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the text output does itself: glyph drawing and the shifting of characters and text.
 */

#include "Text.h"

#include "Display.h"
#include "Font.h"
#include "FontChar.h"
#include "TextError.h"
#include "Transformation/transformation.h"
#include "utl/bit.h"
#include "utl/null_character.h"
#include "utl/result.h"
#include "utl/status.h"

namespace {

/*
 * Whether the pixel at `position` of a font's row or column is lit. Read as a group of one bit,
 * which shifts the word down, rather than by Bit<>::ReadBit(), which builds a mask from the
 * position and cost the AVR 68 bytes of flash here.
 */
template <typename Word>
constexpr bool IsPixelLit(Word word, uint_fast8_t position) {
  return utl::Bit<unsigned>::ReadBitGroup(word, 1u, static_cast<uint8_t>(position)) != 0u;
}

/*
 * The index of `character`'s glyph if it is one appended past the ASCII run of the font tables;
 * false, with `index` left as it was, if it is not. Latin-1's umlauts and its degree sign are
 * nowhere near the run, so they follow its end rather than shifting every index after them, and
 * the numbers are the tables' own.
 */
bool ToAppendedGlyphIndex(char character, uint8_t& index) {
  // NOLINTBEGIN(readability-magic-numbers)
  switch (character) {
    case '\xC4':
      index = 96u;
      return true;
    case '\xD6':
      index = 97u;
      return true;
    case '\xDC':
      index = 98u;
      return true;
    case '\xE4':
      index = 99u;
      return true;
    case '\xF6':
      index = 100u;
      return true;
    case '\xFC':
      index = 101u;
      return true;
    case '\xB0':
      index = 102u;
      return true;
    default:
      return false;
  }
  // NOLINTEND(readability-magic-numbers)
}

}  // namespace

utl::Status Text::SetChar(uint8_t column, uint8_t row, char character, FontType font) {
  utl::Result<uint8_t> const font_index{ConvertCharToFontIndex(character)};
  if (!font_index.IsOk()) {
    return font_index.status();
  }
  return SetFontIndex(column, row, font_index.value(), font);
}

template <typename FontClass>
utl::Status Text::SetFontIndexHorizontal(uint8_t column, uint8_t row, uint8_t font_index) {
  typename FontClass::FontCharType font_char;
  utl::Status const status{FontClass::GetChar(font_index, font_char)};
  if (!status.IsOk()) {
    return status;
  }
  SetCharFontHorizontal(column, row, font_char);
  return utl::Status::Ok();
}

template <typename FontClass>
utl::Status Text::SetFontIndexVertical(uint8_t column, uint8_t row, uint8_t font_index) {
  typename FontClass::FontCharType font_char;
  utl::Status const status{FontClass::GetChar(font_index, font_char)};
  if (!status.IsOk()) {
    return status;
  }
  return SetCharFontVertical(column, row, font_char, FontClass::kHeight);
}

utl::Status Text::SetFontIndex(uint8_t column, uint8_t row, uint8_t font_index, FontType font) {
#if TEXT_SUPPORT_FONT_5X8
  if (font == FontType::kFont5x8) {
    return SetFontIndexVertical<FontSprite5x8>(column, row, font_index);
  }
#endif
#if TEXT_SUPPORT_FONT_7X9
  if (font == FontType::kFont7x9) {
    return SetFontIndexHorizontal<FontCourierNew7x9>(column, row, font_index);
  }
#endif
#if TEXT_SUPPORT_FONT_7X10
  if (font == FontType::kFont7x10) {
    return SetFontIndexHorizontal<FontCourierNew7x10>(column, row, font_index);
  }
#endif
#if TEXT_SUPPORT_FONT_9X10
  if (font == FontType::kFont9x10) {
    return SetFontIndexVertical<FontLucidaSans9x10>(column, row, font_index);
  }
#endif
#if TEXT_SUPPORT_FONT_10X10
  if (font == FontType::kFont10x10) {
    return SetFontIndexHorizontal<FontTahoma10x10>(column, row, font_index);
  }
#endif
  return TextError::kFontNotBuiltIn;
}

void Text::SetCharWithShift(char character, FontType font) {
  state_ = StateType::kCharShift;
  shift_.state = ShiftStateType::kBusy;
  shift_.font = font;
  shift_.character = character;
  shift_.char_width = GetFontCharWidth(font, character);
  shift_.counter = shift_.char_width;
}

void Text::SetTextWithShift(char const* text, FontType font) {
  state_ = StateType::kTextShift;
  shift_.state = ShiftStateType::kIdle;
  shift_.font = font;
  shift_.text = text;
}

void Text::Task(bool show) {
  if (state_ == StateType::kTextShift) {
    StringShiftTask();
    if (show) {
      Display::GetInstance().Show();
    }
  }
  if (state_ == StateType::kCharShift) {
    CharShiftTask();
    if (show) {
      Display::GetInstance().Show();
    }
  }
}

void Text::Stop() {
  state_ = StateType::kIdle;
  shift_.state = ShiftStateType::kIdle;
}

uint8_t Text::GetFontHeight(FontType font) {
#if TEXT_SUPPORT_FONT_5X8
  if (font == FontType::kFont5x8) {
    return FontSprite5x8::kHeight;
  }
#endif
#if TEXT_SUPPORT_FONT_7X9
  if (font == FontType::kFont7x9) {
    return FontCourierNew7x9::kHeight;
  }
#endif
#if TEXT_SUPPORT_FONT_7X10
  if (font == FontType::kFont7x10) {
    return FontCourierNew7x10::kHeight;
  }
#endif
#if TEXT_SUPPORT_FONT_9X10
  if (font == FontType::kFont9x10) {
    return FontLucidaSans9x10::kHeight;
  }
#endif
#if TEXT_SUPPORT_FONT_10X10
  if (font == FontType::kFont10x10) {
    return FontTahoma10x10::kHeight;
  }
#endif
  return 0;
}

uint8_t Text::GetFontWidth(FontType font) {
#if TEXT_SUPPORT_FONT_5X8
  if (font == FontType::kFont5x8) {
    return FontSprite5x8::kWidth;
  }
#endif
#if TEXT_SUPPORT_FONT_7X9
  if (font == FontType::kFont7x9) {
    return FontCourierNew7x9::kWidth;
  }
#endif
#if TEXT_SUPPORT_FONT_7X10
  if (font == FontType::kFont7x10) {
    return FontCourierNew7x10::kWidth;
  }
#endif
#if TEXT_SUPPORT_FONT_9X10
  if (font == FontType::kFont9x10) {
    return FontLucidaSans9x10::kWidth;
  }
#endif
#if TEXT_SUPPORT_FONT_10X10
  if (font == FontType::kFont10x10) {
    return FontTahoma10x10::kWidth;
  }
#endif
  return 0;
}

template <typename FontClass>
uint8_t Text::GetCharWidth(uint8_t font_index) {
  typename FontClass::FontCharType font_char;
  if (!FontClass::GetChar(font_index, font_char).IsOk()) {
    return 0u;
  }
  return font_char.GetWidth();
}

uint8_t Text::GetFontCharWidth(FontType font, char character) {
  // A character without a glyph is shifted through as the space, so it is as wide as one.
  uint8_t const font_index{ConvertCharToFontIndex(character).ValueOr(kSpaceFontIndex)};

#if TEXT_SUPPORT_FONT_5X8
  if (font == FontType::kFont5x8) {
    return GetCharWidth<FontSprite5x8>(font_index);
  }
#endif
#if TEXT_SUPPORT_FONT_7X9
  if (font == FontType::kFont7x9) {
    return GetCharWidth<FontCourierNew7x9>(font_index);
  }
#endif
#if TEXT_SUPPORT_FONT_7X10
  if (font == FontType::kFont7x10) {
    return GetCharWidth<FontCourierNew7x10>(font_index);
  }
#endif
#if TEXT_SUPPORT_FONT_9X10
  if (font == FontType::kFont9x10) {
    return GetCharWidth<FontLucidaSans9x10>(font_index);
  }
#endif
#if TEXT_SUPPORT_FONT_10X10
  if (font == FontType::kFont10x10) {
    return GetCharWidth<FontTahoma10x10>(font_index);
  }
#endif
  return 0;
}

Orientation Text::GetFontOrientation(FontType font) {
#if TEXT_SUPPORT_FONT_5X8
  if (font == FontType::kFont5x8) {
    return FontSprite5x8::kOrientation;
  }
#endif
#if TEXT_SUPPORT_FONT_7X9
  if (font == FontType::kFont7x9) {
    return FontCourierNew7x9::kOrientation;
  }
#endif
#if TEXT_SUPPORT_FONT_7X10
  if (font == FontType::kFont7x10) {
    return FontCourierNew7x10::kOrientation;
  }
#endif
#if TEXT_SUPPORT_FONT_9X10
  if (font == FontType::kFont9x10) {
    return FontLucidaSans9x10::kOrientation;
  }
#endif
#if TEXT_SUPPORT_FONT_10X10
  if (font == FontType::kFont10x10) {
    return FontTahoma10x10::kOrientation;
  }
#endif
  return Orientation::kOrientationNone;
}

void Text::StringShiftTask() {
  if (shift_.state == ShiftStateType::kIdle) {
    /* If end of string is not reached, load next char */
    if (*shift_.text != utl::kNullCharacter) {
      shift_.character = *shift_.text;
      shift_.state = ShiftStateType::kBusy;
      shift_.char_width = GetFontCharWidth(shift_.font, shift_.character);
      shift_.counter = shift_.char_width;
      CharShiftTask();
      /*
       * A pointer to the terminator as it stands at each step rather than a view: the text
       * overlay writes a new text into the buffer under way, and a length fixed at the start
       * would read past the new one's end.
       */
      shift_.text++;  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    } else {          /* otherwise task has finished */
      if (state_ == StateType::kTextShift) {
        state_ = StateType::kIdle;
      }
      transformation::ShiftLeft();
    }
  } else {
    /* go on shifting char */
    CharShiftTask();
  }
}

void Text::CharShiftTask() {
  if (shift_.state == ShiftStateType::kBusy) {
    transformation::ShiftLeft();
    if (shift_.counter == 0u) {
      shift_.state = ShiftStateType::kIdle;
      if (state_ == StateType::kCharShift) {
        state_ = StateType::kIdle;
      }
    } else {
      shift_.counter--;
      uint8_t const column{
          static_cast<uint8_t>(DISPLAY_NUMBER_OF_COLUMNS - shift_.char_width + shift_.counter)};
      uint8_t const row{GetRowCenter(shift_.font)};
      /*
       * A character SetChar refuses is shifted through as a space, which is the blank
       * glyph and therefore clears the cells the previous step wrote. Leaving it out
       * instead would smear those pixels across the display for as long as the text
       * runs. The width was already taken from the same substitute.
       */
      if (!SetChar(column, row, shift_.character, shift_.font).IsOk()) {
        SetChar(column, row, ' ', shift_.font);
      }
    }
  }
}

template <typename RowType, uint8_t RowsSize>
void Text::SetCharFontHorizontal(uint8_t column, uint8_t row,
                                 FontCharHorizontal<RowType, RowsSize> const& font_char) {
  // Up to the glyph's own rows, which are the font's height: no row read can fail.
  for (uint_fast8_t font_row{0u}; font_row < font_char.GetNumberOfRows(); font_row++) {
    uint8_t const row_abs{static_cast<uint8_t>(row + font_row)};
    SetCharRow(font_char.GetRow(static_cast<uint8_t>(font_row)), column, row_abs,
               font_char.GetWidth());
  }
}

template <typename RowType>
// A row on the grid and the width of a glyph, which its one caller takes from the glyph itself.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
void Text::SetCharRow(RowType char_row, uint8_t column, uint8_t row_abs, uint8_t font_width) {
  // Only the part of the row that lies on the grid is written, so no write can fail.
  for (uint_fast8_t font_column{0u}; font_column < font_width; font_column++) {
    uint8_t const column_abs{static_cast<uint8_t>(column + font_column)};
    if ((column_abs < DISPLAY_NUMBER_OF_COLUMNS) && (row_abs < DISPLAY_NUMBER_OF_ROWS)) {
      Display::GetInstance().WritePixel(column_abs, row_abs, IsPixelLit(char_row, font_column));
    } else {
      break;
    }
  }
}

template <typename ColumnType, uint8_t ColumnsSize>
utl::Status Text::SetCharFontVertical(uint8_t column, uint8_t row,
                                      FontCharVertical<ColumnType, ColumnsSize> const& font_char,
                                      uint8_t font_height) {
  for (uint_fast8_t font_column{0u}; font_column < font_char.GetWidth(); font_column++) {
    utl::Result<ColumnType> const char_column{
        font_char.GetColumn(static_cast<uint8_t>(font_column))};
    uint8_t const column_abs{static_cast<uint8_t>(column + font_column)};
    if (!char_column.IsOk()) {
      return char_column.status();
    }
    SetCharColumn(char_column.value(), column_abs, row, font_height);
  }
  return utl::Status::Ok();
}

template <typename ColumnType>
void Text::SetCharColumn(ColumnType char_column, uint8_t column_abs, uint8_t row,
                         uint8_t font_height) {
  // Only the part of the column that lies on the grid is written, so no write can fail.
  for (uint_fast8_t font_row{0u}; font_row < font_height; font_row++) {
    uint8_t const row_abs{static_cast<uint8_t>(row + font_row)};
    if ((column_abs < DISPLAY_NUMBER_OF_COLUMNS) && (row_abs < DISPLAY_NUMBER_OF_ROWS)) {
      Display::GetInstance().WritePixel(column_abs, row_abs, IsPixelLit(char_column, font_row));
    } else {
      break;
    }
  }
}

// Converts `character` to the index of its glyph in the font tables.
utl::Result<uint8_t> Text::ConvertCharToFontIndex(char character) {
  uint8_t appended{0u};

  if (ToAppendedGlyphIndex(character, appended)) {
    return appended;
  }
  /*
   * For all others only add the offset - within both bounds, and compared as a byte.
   * Whether char is signed is the platform's decision: where it is not, and AVR is one
   * of those, every Latin-1 byte above the six umlauts passes a lower bound on its own
   * and indexes past the end of a font table that has 102 entries.
   */
  uint8_t const value{static_cast<uint8_t>(character)};

  if ((value >= kAsciiCharMin) && (value <= kAsciiCharMax)) {
    return static_cast<uint8_t>(value - kAsciiCharMin);
  }
  return TextError::kNoGlyph;
}
