// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// Which characters the text overlay can draw, through the entry point that refuses the rest.

#include "Text.h"

#include <gtest/gtest.h>

#include <array>
#include <string>

#include "Display.h"
#include "Pixels.h"
#include "TextError.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the text overlay draws the characters its font tables hold and refuses the rest,
 * checked through the one entry point that says so: `SetChar()` refuses what it cannot map to a
 * glyph. The font tables hold 103 entries - ASCII 0x20 to 0x7F, then the six umlauts and the degree
 * sign - and the conversion used to check only the lower bound. Where char is unsigned, which is
 * what AVR makes it, every other Latin-1 byte passed that check and indexed past the end of the
 * table. The host cannot show that: char is signed here, so those bytes come out negative and are
 * refused for the wrong reason. The case is checked anyway, because it is the one a port would
 * meet.
 *
 * - Every printable ASCII character and every umlaut: drawn.
 * - A control character, the last one below the space and a Latin-1 byte that is none of the seven:
 *   refused for having no glyph.
 * - A font past the last: refused as not built in.
 * - The degree sign in every font: drawn, and not as the space.
 * - A letter in every font: a width, and drawn.
 */
TEST(TextTest, DrawsEveryPrintableCharacterAndRefusesTheRest) {
  Text& text{Text::GetInstance()};

  for (char character{' '}; character < '\x7F'; character++) {
    if (!text.SetChar(0u, 0u, character, Text::FontType::kFont5x8).IsOk()) {
      EXPECT_TRUE(false) << "every printable character must have a glyph";
      break;
    }
  }

  EXPECT_EQ(text.SetChar(0u, 0u, '\n', Text::FontType::kFont5x8), TextError::kNoGlyph)
      << "a control character has no glyph";
  EXPECT_EQ(text.SetChar(0u, 0u, '\x1F', Text::FontType::kFont5x8), TextError::kNoGlyph)
      << "and neither has the last one below the space";

  /* The umlauts, which sit behind the ASCII range in every table. */
  std::array const umlauts{'\xC4', '\xD6', '\xDC', '\xE4', '\xF6', '\xFC'};
  for (char const umlaut : umlauts) {
    if (!text.SetChar(0u, 0u, umlaut, Text::FontType::kFont5x8).IsOk()) {
      EXPECT_TRUE(false) << "every umlaut must have a glyph";
      break;
    }
  }

  EXPECT_EQ(text.SetChar(0u, 0u, '\xE0', Text::FontType::kFont5x8), TextError::kNoGlyph)
      << "a Latin-1 byte that is none of the seven must be refused";

  // Every font is built in here, so a font past the last is the one that is not.
  EXPECT_EQ(text.SetChar(0u, 0u, 'A', static_cast<Text::FontType>(Text::kNumberOfFonts)),
            TextError::kFontNotBuiltIn)
      << "and a glyph that has one, in a font that is not built in";

  /*
   * The degree sign, appended past the umlauts so the temperature overlay can show a
   * reading rather than spell its unit out. Checked by what reaches the display rather
   * than by the width: an unmapped byte falls back to the space, and in the 5x8 table the
   * space is exactly as wide as the sign, so a width test would pass on the fallback.
   */
  for (uint8_t font{0u}; font < Text::kNumberOfFonts; font++) {
    auto const font_type{static_cast<Text::FontType>(font)};
    std::string description;

    Display::GetInstance().Clear();
    description = "font " + std::to_string(font) + " must draw the degree sign";
    EXPECT_TRUE(text.SetChar(0u, 0u, '\xB0', font_type).IsOk() && IsAnyPixelLit(ReadPixels()))
        << description.c_str();
  }

  /*
   * The scrolling text the overlay actually uses goes through the form of the conversion
   * that answers an index rather than a code, and substitutes the space where it cannot
   * map a byte. So the sign has to be checked there as well, and against the space rather
   * than against an empty display - a fallback would light nothing and look like a blank
   * glyph.
   */
  Display::GetInstance().Clear();
  text.SetChar(0u, 0u, '\xB0', Text::FontType::kFont5x8);
  PixelBufferType const sign{ReadPixels()};

  Display::GetInstance().Clear();
  text.SetChar(0u, 0u, ' ', Text::FontType::kFont5x8);
  PixelBufferType const space{ReadPixels()};

  EXPECT_FALSE(ArePixelsEqual(sign, space))
      << "the substituting conversion must not fall back to the space";

  // Every font carries the same character set, and a glyph nobody can see would be a
  // table read as the wrong packing.
  for (uint8_t font{0u}; font < Text::kNumberOfFonts; font++) {
    auto const font_type{static_cast<Text::FontType>(font)};
    std::string description;

    description = "font " + std::to_string(font) + " must have a width for a letter";
    EXPECT_GT(Text::GetFontCharWidth(font_type, 'A'), 0u) << description.c_str();

    description = "font " + std::to_string(font) + " must be able to draw a letter";
    EXPECT_TRUE(text.SetChar(0u, 0u, 'A', font_type).IsOk()) << description.c_str();
  }

  Display::GetInstance().Clear();
}

/*!
 * Test that the scrolling path draws every character, including the ones `SetChar()` refuses, which
 * it shifts through as the space. It used to reach a second entry point that substituted the space
 * silently; there is one entry point now, so the substitution is where the scrolling task can be
 * read to make it - and it has to keep happening, because the space is the blank glyph and drawing
 * it is what clears the cells the previous shift step wrote. Leaving the character out would smear
 * those pixels along the display for as long as the text runs. Checked against the space over a lit
 * display rather than an empty one: on a dark display drawing a blank glyph and drawing nothing at
 * all are the same picture.
 */
TEST(TextTest, ShiftsACharacterWithoutAGlyphAsASpace) {
  Text& text{Text::GetInstance()};
  Display& display{Display::GetInstance()};

  auto const shift_over{[&](char character) {
    text.Stop();
    display.Clear();
    /* Something to clear, in every pixel the glyph could touch. */
    display.Test();
    text.SetCharWithShift(character, Text::FontType::kFont5x8);

    for (uint8_t step{0u};
         (step < DISPLAY_NUMBER_OF_COLUMNS) && (text.GetState() != Text::StateType::kIdle);
         step++) {
      text.Task();
    }
    return ReadPixels();
  }};

  PixelBufferType const unmapped{shift_over('\xE0')};
  PixelBufferType const space{shift_over(' ')};
  PixelBufferType const letter{shift_over('A')};

  EXPECT_TRUE(ArePixelsEqual(unmapped, space))
      << "a character with no glyph must shift through as the space";
  // Otherwise the case above would also pass on a display the shift left dark, which is
  // the one picture that says nothing about what was drawn into it.
  EXPECT_FALSE(ArePixelsEqual(letter, space))
      << "while a letter must not leave the same picture as the space";
  EXPECT_TRUE(IsAnyPixelLit(space))
      << "and the shift must leave something lit to have cleared around";

  text.Stop();
  display.Clear();
}

}  // namespace
