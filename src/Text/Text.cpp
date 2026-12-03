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

StdReturnType Text::SetChar(byte column, byte row, char character, FontType font) {
  byte font_index;
  if (ConvertCharToFontIndex(character, font_index) == kENotOk) return kENotOk;

  return SetFontIndex(column, row, font_index, font);
}

StdReturnType Text::SetFontIndex(byte column, byte row, byte font_index, FontType font) {
#if (TEXT_SUPPORT_FONT_5X8 == STD_ON)
  if (font == FontType::kFont5x8) {
    FontSprite5x8::FontCharType font_char;
    if (FontSprite5x8::GetChar(font_index, font_char) == kENotOk) {
      return kENotOk;
    }
    return SetCharFontVertical(column, row, font_char, FontSprite5x8::kHeight);
  }
#endif
#if (TEXT_SUPPORT_FONT_7X9 == STD_ON)
  if (font == FontType::kFont7x9) {
    FontCourierNew7x9::FontCharType font_char;
    if (FontCourierNew7x9::GetChar(font_index, font_char) == kENotOk) {
      return kENotOk;
    }
    return SetCharFontHorizontal(column, row, font_char, FontCourierNew7x9::kHeight);
  }
#endif
#if (TEXT_SUPPORT_FONT_7X10 == STD_ON)
  if (font == FontType::kFont7x10) {
    FontCourierNew7x10::FontCharType font_char;
    if (FontCourierNew7x10::GetChar(font_index, font_char) == kENotOk) {
      return kENotOk;
    }
    return SetCharFontHorizontal(column, row, font_char, FontCourierNew7x10::kHeight);
  }
#endif
#if (TEXT_SUPPORT_FONT_9X10 == STD_ON)
  if (font == FontType::kFont9x10) {
    FontLucidaSans9x10::FontCharType font_char;
    if (FontLucidaSans9x10::GetChar(font_index, font_char) == kENotOk) {
      return kENotOk;
    }
    return SetCharFontVertical(column, row, font_char, FontLucidaSans9x10::kHeight);
  }
#endif
#if (TEXT_SUPPORT_FONT_10X10 == STD_ON)
  if (font == FontType::kFont10x10) {
    FontTahoma10x10::FontCharType font_char;
    if (FontTahoma10x10::GetChar(font_index, font_char) == kENotOk) {
      return kENotOk;
    }
    return SetCharFontHorizontal(column, row, font_char, FontTahoma10x10::kHeight);
  }
#endif
  return kENotOk;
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

byte Text::GetFontHeight(FontType font) {
#if (TEXT_SUPPORT_FONT_5X8 == STD_ON)
  if (font == FontType::kFont5x8) return FontSprite5x8::kHeight;
#endif
#if (TEXT_SUPPORT_FONT_7X9 == STD_ON)
  if (font == FontType::kFont7x9) return FontCourierNew7x9::kHeight;
#endif
#if (TEXT_SUPPORT_FONT_7X10 == STD_ON)
  if (font == FontType::kFont7x10) return FontCourierNew7x10::kHeight;
#endif
#if (TEXT_SUPPORT_FONT_9X10 == STD_ON)
  if (font == FontType::kFont9x10) return FontLucidaSans9x10::kHeight;
#endif
#if (TEXT_SUPPORT_FONT_10X10 == STD_ON)
  if (font == FontType::kFont10x10) return FontTahoma10x10::kHeight;
#endif
  return 0;
}

byte Text::GetFontWidth(FontType font) {
#if (TEXT_SUPPORT_FONT_5X8 == STD_ON)
  if (font == FontType::kFont5x8) return FontSprite5x8::kWidth;
#endif
#if (TEXT_SUPPORT_FONT_7X9 == STD_ON)
  if (font == FontType::kFont7x9) return FontCourierNew7x9::kWidth;
#endif
#if (TEXT_SUPPORT_FONT_7X10 == STD_ON)
  if (font == FontType::kFont7x10) return FontCourierNew7x10::kWidth;
#endif
#if (TEXT_SUPPORT_FONT_9X10 == STD_ON)
  if (font == FontType::kFont9x10) return FontLucidaSans9x10::kWidth;
#endif
#if (TEXT_SUPPORT_FONT_10X10 == STD_ON)
  if (font == FontType::kFont10x10) return FontTahoma10x10::kWidth;
#endif
  return 0;
}

template <typename FontClass>
byte Text::GetCharWidth(byte font_index) {
  typename FontClass::FontCharType font_char;
  if (FontClass::GetChar(font_index, font_char) == kENotOk) {
    return 0u;
  }
  return font_char.GetWidth();
}

byte Text::GetFontCharWidth(FontType font, char character) {
  byte font_index;
  if (ConvertCharToFontIndex(character, font_index) == kENotOk) {
    // A character without a glyph is shifted through as the space, so it is as wide as one.
    font_index = kSpaceFontIndex;
  }

#if (TEXT_SUPPORT_FONT_5X8 == STD_ON)
  if (font == FontType::kFont5x8) return GetCharWidth<FontSprite5x8>(font_index);
#endif
#if (TEXT_SUPPORT_FONT_7X9 == STD_ON)
  if (font == FontType::kFont7x9) return GetCharWidth<FontCourierNew7x9>(font_index);
#endif
#if (TEXT_SUPPORT_FONT_7X10 == STD_ON)
  if (font == FontType::kFont7x10) return GetCharWidth<FontCourierNew7x10>(font_index);
#endif
#if (TEXT_SUPPORT_FONT_9X10 == STD_ON)
  if (font == FontType::kFont9x10) return GetCharWidth<FontLucidaSans9x10>(font_index);
#endif
#if (TEXT_SUPPORT_FONT_10X10 == STD_ON)
  if (font == FontType::kFont10x10) return GetCharWidth<FontTahoma10x10>(font_index);
#endif
  return 0;
}

Orientation Text::GetFontOrientation(FontType font) {
#if (TEXT_SUPPORT_FONT_5X8 == STD_ON)
  if (font == FontType::kFont5x8) return FontSprite5x8::kOrientation;
#endif
#if (TEXT_SUPPORT_FONT_7X9 == STD_ON)
  if (font == FontType::kFont7x9) return FontCourierNew7x9::kOrientation;
#endif
#if (TEXT_SUPPORT_FONT_7X10 == STD_ON)
  if (font == FontType::kFont7x10) return FontCourierNew7x10::kOrientation;
#endif
#if (TEXT_SUPPORT_FONT_9X10 == STD_ON)
  if (font == FontType::kFont9x10) return FontLucidaSans9x10::kOrientation;
#endif
#if (TEXT_SUPPORT_FONT_10X10 == STD_ON)
  if (font == FontType::kFont10x10) return FontTahoma10x10::kOrientation;
#endif
  return Orientation::kOrientationNone;
}

void Text::StringShiftTask() {
  if (shift_.state == ShiftStateType::kIdle) {
    /* If end of string is not reached, load next char */
    if (*shift_.text != STD_NULL_CHARACTER) {
      shift_.character = *shift_.text;
      shift_.state = ShiftStateType::kBusy;
      shift_.char_width = GetFontCharWidth(shift_.font, shift_.character);
      shift_.counter = shift_.char_width;
      CharShiftTask();
      shift_.text++;
    } else { /* otherwise task has finished */
      if (state_ == StateType::kTextShift) state_ = StateType::kIdle;
      wc_transformation_.ShiftLeft();
    }
  } else {
    /* go on shifting char */
    CharShiftTask();
  }
}

void Text::CharShiftTask() {
  if (shift_.state == ShiftStateType::kBusy) {
    wc_transformation_.ShiftLeft();
    if (shift_.counter == 0u) {
      shift_.state = ShiftStateType::kIdle;
      if (state_ == StateType::kCharShift) state_ = StateType::kIdle;
    } else {
      shift_.counter--;
      byte column =
          static_cast<byte>(DISPLAY_NUMBER_OF_COLUMNS - shift_.char_width + shift_.counter);
      byte row = GetRowCenter(shift_.font);
      /*
       * A character SetChar refuses is shifted through as a space, which is the blank
       * glyph and therefore clears the cells the previous step wrote. Leaving it out
       * instead would smear those pixels across the display for as long as the text
       * runs. The width was already taken from the same substitute.
       */
      if (SetChar(column, row, shift_.character, shift_.font) == kENotOk) {
        SetChar(column, row, ' ', shift_.font);
      }
    }
  }
}

template <typename RowType, byte RowsSize>
StdReturnType Text::SetCharFontHorizontal(byte column, byte row,
                                          FontCharHorizontal<RowType, RowsSize> const& font_char,
                                          byte font_height) {
  for (byte font_row = 0u; font_row < font_height; font_row++) {
    RowType char_row;
    byte row_abs = row + font_row;
    if (font_char.GetRow(font_row, char_row) == kENotOk) {
      return kENotOk;
    }
    if (SetCharRow(char_row, column, row_abs, font_char.GetWidth()) == kENotOk) {
      return kENotOk;
    }
  }
  return kEOk;
}

template <typename RowType>
StdReturnType Text::SetCharRow(RowType char_row, byte column, byte row_abs, byte font_width) {
  StdReturnType return_value{kEOk};

  for (byte font_column = 0u; font_column < font_width; font_column++) {
    byte column_abs = column + font_column;
    if (column_abs < DISPLAY_NUMBER_OF_COLUMNS && row_abs < DISPLAY_NUMBER_OF_ROWS) {
      if (Display::GetInstance().WritePixel(column_abs, row_abs, bitRead(char_row, font_column)) ==
          kENotOk) {
        return_value = kENotOk;
      }
    } else {
      break;
    }
  }
  return return_value;
}

template <typename ColumnType, byte ColumnsSize>
StdReturnType Text::SetCharFontVertical(byte column, byte row,
                                        FontCharVertical<ColumnType, ColumnsSize> const& font_char,
                                        byte font_height) {
  for (byte font_column = 0u; font_column < font_char.GetWidth(); font_column++) {
    ColumnType char_column;
    byte column_abs = column + font_column;
    if (font_char.GetColumn(font_column, char_column) == kENotOk) {
      return kENotOk;
    }
    if (SetCharColumn(char_column, column_abs, row, font_height) == kENotOk) {
      return kENotOk;
    }
  }
  return kEOk;
}

template <typename ColumnType>
StdReturnType Text::SetCharColumn(ColumnType char_column, byte column_abs, byte row,
                                  byte font_height) {
  StdReturnType return_value{kEOk};

  for (byte font_row = 0u; font_row < font_height; font_row++) {
    byte row_abs = row + font_row;
    if (column_abs < DISPLAY_NUMBER_OF_COLUMNS && row_abs < DISPLAY_NUMBER_OF_ROWS) {
      if (Display::GetInstance().WritePixel(column_abs, row_abs, bitRead(char_column, font_row)) ==
          kENotOk) {
        return_value = kENotOk;
      }
    } else {
      break;
    }
  }
  return return_value;
}

// Converts `character` to the index of its glyph in the font tables. kENotOk for a character
// without a glyph, with `index` left as it was.
StdReturnType Text::ConvertCharToFontIndex(char character, byte& index) {
  StdReturnType return_value = kENotOk;

  /* for umlauts we need a special treatment */
  if ('\xC4' == character) {
    index = 96u;
    return_value = kEOk;
  } else if ('\xD6' == character) {
    index = 97u;
    return_value = kEOk;
  } else if ('\xDC' == character) {
    index = 98u;
    return_value = kEOk;
  } else if ('\xE4' == character) {
    index = 99u;
    return_value = kEOk;
  } else if ('\xF6' == character) {
    index = 100u;
    return_value = kEOk;
  } else if ('\xFC' == character) {
    index = 101u;
    return_value = kEOk;
  } else if ('\xB0' == character) {
    // The degree sign sits with them for the same reason: Latin-1 0xB0 is nowhere near the
    // ASCII run, so it is appended past its end rather than shifting every index after it.
    index = 102u;
    return_value = kEOk;
  } else {
    /*
     * For all others only add the offset - within both bounds, and compared as a byte.
     * Whether char is signed is the platform's decision: where it is not, and AVR is one
     * of those, every Latin-1 byte above the six umlauts passes a lower bound on its own
     * and indexes past the end of a font table that has 102 entries.
     */
    byte const value = static_cast<byte>(character);

    if ((value >= kAsciiCharMin) && (value <= kAsciiCharMax)) {
      index = static_cast<byte>(value - kAsciiCharMin);
      return_value = kEOk;
    }
  }
  return return_value;
}
