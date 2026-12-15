// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What reaches the pixels: the word-set latch, the fade, the colour channels and the letter table.

#include "Display.h"

#include <gtest/gtest.h>

#include "Animations.h"
#include "Clock.h"
#include "Display/display_characters.h"
#include "Display/display_words.h"
#include "DisplayColor.h"
#include "DisplayManager.h"
#include "GammaCorrection/gamma_correction.h"
#include "Pixels.h"
#include "RealTimeClock.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"
#include "utl/bit.h"
#include "utl/index_error.h"
#include "utl/result.h"
#include "utl/utility.h"

#if DISPLAY_COLOR_SUPPORT_DIMMING
namespace {

// What dimming makes of a channel at a brightness: the scaled value, but never 0 for a channel
// that is lit, so a dim word does not go dark.
uint8_t ExpectedDimmed(unsigned channel, unsigned brightness) {
  if (channel == 0u) {
    return 0u;
  }
  uint32_t const scaled{(static_cast<uint32_t>(channel) * brightness) / 256u};
  return (scaled == 0u) ? 1u : static_cast<uint8_t>(scaled);
}

}  // namespace
#endif

// Only where the colour does the dimming: where the strip does it, DisplayColor keeps no
// dimmed copy, and what this would check is the strip's master.
TEST(DisplayTest, ColourDimmingAcrossByteRange) {
#if DISPLAY_COLOR_SUPPORT_DIMMING
  DisplayColor color;
  bool all_match{true};
  for (unsigned channel{0u}; channel <= 255u; ++channel) {
    uint8_t const level{static_cast<uint8_t>(channel)};
    color.SetColor(Pixel(level, level, level));
    for (unsigned brightness{0u}; brightness <= 255u; ++brightness) {
      color.DimmColors(static_cast<uint8_t>(brightness));
      uint8_t const expected{ExpectedDimmed(channel, brightness)};
      all_match = all_match && (color.GetColorRedDimmed() == expected) &&
                  (color.GetColorGreenDimmed() == expected) &&
                  (color.GetColorBlueDimmed() == expected);
    }
  }
  EXPECT_TRUE(all_match)
      << "dimming must scale every byte pair without overflow and retain the minimum level";
  EXPECT_EQ(color.GetColorRed(), 255u) << "dimming must preserve the configured colour";

  /* The case the loop above walks only on the diagonal: a colour with a channel at 0. */
  color.SetColor(Pixel(255u, 0u, 0u));
  color.DimmColors(0u);
  EXPECT_EQ(color.GetColorRedDimmed(), 1u)
      << "a pure red at the lowest brightness must keep its red at the minimum";
  EXPECT_TRUE((color.GetColorGreenDimmed() == 0u) && (color.GetColorBlueDimmed() == 0u))
      << "and must not gain the green and blue it does not have";
  color.DimmColors(128u);
  EXPECT_TRUE((color.GetColorGreenDimmed() == 0u) && (color.GetColorBlueDimmed() == 0u))
      << "at any brightness";
#endif
}

/*
 * The curve's ends, its shape and a value from each end of the shift range. The middle
 * ones are what the construction gives directly: one stored value, shifted once per
 * doubling below the top.
 */
TEST(DisplayTest, GammaCorrectionCurve) {
  EXPECT_EQ(gamma_correction::Correct(0u), 0u)
      << "a setting of 0 must stay 0, not the faintest light";
  EXPECT_EQ(gamma_correction::Correct(1u), 1u)
      << "the first step above 0 must be the faintest light there is";
  EXPECT_EQ(gamma_correction::Correct(255u), 255u) << "the full setting must stay full";

  bool rising{true};
  for (unsigned value{1u}; value <= 255u; ++value) {
    rising = rising && (gamma_correction::Correct(static_cast<uint8_t>(value - 1u)) <=
                        gamma_correction::Correct(static_cast<uint8_t>(value)));
  }
  EXPECT_TRUE(rising)
      << "the curve must never fall, not even where one doubling hands over to the next";

  EXPECT_TRUE((gamma_correction::Correct(31u) == 1u) && (gamma_correction::Correct(32u) == 2u))
      << "the first doubling must end at setting 31 and the second begin at 32";
  EXPECT_EQ(gamma_correction::Correct(128u), 16u)
      << "half the setting must be 133 shifted down three doublings";
  EXPECT_EQ(gamma_correction::Correct(254u), 255u)
      << "the last step must be the top of the stored doubling, unshifted";
}

namespace {

// How much light the whole display is putting out, which is what a fade changes and a
// redraw does not.
uint32_t TotalIntensity(PixelBufferType const& pixels) {
  uint32_t total{0u};

  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    total += pixels[index].GetRed();
    total += pixels[index].GetGreen();
    total += pixels[index].GetBlue();
  }
  return total;
}

}  // namespace

/*
 * The latch itself: the display is redrawn when the word set changes and left alone
 * when it does not. Pixels::IsDirty() is what makes "left alone" observable at all - the
 * buffer staying equal would not tell a skipped redraw from one that rewrote the same
 * words.
 */
TEST(DisplayTest, DisplayManagerRedrawsOnAWordChangeOnly) {
  Clock::GetInstance().SetMode(Clock::ModeType::kWessi);
  // Without an animation the word change draws straight to the buffer, so what the
  // latch decided is visible in the same task.
  Animations::GetInstance().SetMode(Animations::ModeType::kFixed);
  Animations::GetInstance().SetAnimation(Animations::AnimationIdType::kNone);

  Pixels& pixels{Pixels::GetInstance()};
  DisplayManager& display_manager{DisplayManager::GetInstance()};

  ShowClockFace(9u, 0u);
  SetTime(10u, 4u, 0u);
  pixels.ClearDirty();
  display_manager.Task();
  EXPECT_TRUE(pixels.IsDirty()) << "a task on a new word set must draw it";

  PixelBufferType const after_first_task{ReadPixels()};
  EXPECT_TRUE(IsAnyPixelLit(after_first_task)) << "the new word set must light some letters";

  /* Same five-minute step, one task later. */
  SetTime(10u, 4u, 30u);
  pixels.ClearDirty();
  display_manager.Task();
  EXPECT_FALSE(pixels.IsDirty()) << "an unchanged word set must not redraw";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), after_first_task))
      << "an unchanged word set must leave the letters as they were";

  SetTime(10u, 5u, 0u);
  pixels.ClearDirty();
  display_manager.Task();
  EXPECT_TRUE(pixels.IsDirty()) << "a word change must redraw";
  EXPECT_FALSE(ArePixelsEqual(ReadPixels(), after_first_task))
      << "a word change must reach the letters";

  /* And back to standing still on the new step. */
  PixelBufferType const after_change{ReadPixels()};
  SetTime(10u, 9u, 59u);
  pixels.ClearDirty();
  display_manager.Task();
  EXPECT_FALSE(pixels.IsDirty()) << "the rest of the step must not redraw either";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), after_change))
      << "the rest of the step must leave the letters as they were";
}

/*
 * The fade's own promise, which the display it leaves behind cannot show: that it dims on
 * the way. It used to count a brightness nobody applied - the variable went down and up
 * and reached no pixel - so the animation was a pause with a hard change at the end of it.
 * The other half of this is what it must not touch: the brightness setting, which is what
 * Persistence writes to the store. A fade that dimmed by turning the setting down would
 * save its own half-way value as what the user asked for.
 */
TEST(DisplayTest, FadeDimsAndComesBack) {
  Animations& animations{Animations::GetInstance()};
  Display& display{Display::GetInstance()};

  // The case measures what reaches the output.
  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 35u)};
  uint8_t const brightness_before{display.GetBrightness()};

  DrawClockFace(10u, 4u);
  // As the next task would: the current limit follows the letters that are lit, and until now
  // those were what the case before left on the display.
  display.ApplyBrightness();
  uint32_t const intensity_before{TotalIntensity(ReadOutputPixels())};

  animations.SetAnimation(Animations::AnimationIdType::kFade);
  animations.SetTime(10u, 35u);

  // Far enough in to be measurable, far short of the swap: the level counts down one per
  // task from 255.
  for (int tick{0}; tick < 64; tick++) {
    animations.Task(true);
  }
  /*
   * At the output, because that is where the dimming is in both configurations: in the
   * colour's dimmed copy, or in the strip's master where the strip does the dimming and the
   * buffer keeps every colour at full strength.
   */
  EXPECT_LT(TotalIntensity(ReadOutputPixels()), intensity_before)
      << "the fade must dim what is on the display";

  int ticks{0};
  while ((animations.GetState() == Animations::StateType::kPending) && (ticks < 5000)) {
    animations.Task(true);
    ticks++;
  }

  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "the fade must come back to full brightness";
  EXPECT_EQ(display.GetBrightness(), brightness_before)
      << "the fade must leave the brightness setting alone";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*
 * Switching the display off and on again, seen where it happens: the output rather than
 * the buffer. disable() leaves every colour in the buffer where it was and takes the
 * brightness to zero, so a check on the buffer alone would call a dark clock lit.
 */
TEST(DisplayTest, OffAndOnAgain) {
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

/*
 * What "one further" means for a switch: the other one. The toggle is the whole of what a
 * button on the case can send, so it has to agree with the enable and disable a phone
 * sends - a toggle that only tracked its own calls would drift apart from ids 3 and 4 the
 * first time both were used.
 */
TEST(DisplayTest, ToggleFollowsTheState) {
  Display& display{Display::GetInstance()};
  uint8_t const brightness_before{display.GetBrightness()};

  display.Enable();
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

/*
 * The two settings that are a yes or a no, turned round by a control that cannot read
 * them. Both go through the setters that apply what they set, so this also says that a
 * toggle does not need a task to take effect.
 */
TEST(DisplayTest, BrightnessTogglesInvertTheSetting) {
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

/*
 * What the colour reset needs to be worth having, and what it did not have: a colour that
 * reaches the strip. The pixels carry the colour already dimmed by the brightness, and that
 * dimmed copy used to be recomputed only when the brightness moved - so every colour change,
 * the reset and the six increment procedures alike, stayed invisible until something else
 * happened to touch the brightness. A redraw did not help: it wrote the same stale copy.
 */
TEST(DisplayTest, ColourChangesReachTheStrip) {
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

/*
 * Guards a swap that this simulator cannot show: Pixel keeps its channels in the WS2812
 * wire order rather than in argument order, so a constructor that filled the raw array
 * positionally put red where GetRed() does not look. Every colour built that way so far
 * was grey or black, which hides it, and the window renders brightness rather than hue,
 * which hides it again - it would first have appeared on the strip.
 */
TEST(DisplayTest, PixelColorChannels) {
  Pixel const color{10u, 20u, 30u};

  EXPECT_EQ(color.GetRed(), 10u) << "the first constructor argument must be red";
  EXPECT_EQ(color.GetGreen(), 20u) << "the second constructor argument must be green";
  EXPECT_EQ(color.GetBlue(), 30u) << "the third constructor argument must be blue";

  Pixel assigned;
  assigned.SetPixel(10u, 20u, 30u);
  EXPECT_TRUE((assigned.GetRed() == color.GetRed()) && (assigned.GetGreen() == color.GetGreen()) &&
              (assigned.GetBlue() == color.GetBlue()))
      << "setPixel and the constructor must place the channels alike";

  Pixel individual;
  individual.SetRed(10u);
  individual.SetGreen(20u);
  individual.SetBlue(30u);
  EXPECT_TRUE((individual.GetRed() == color.GetRed()) &&
              (individual.GetGreen() == color.GetGreen()) &&
              (individual.GetBlue() == color.GetBlue()))
      << "the per-channel setters must place the channels alike";
}

/*
 * The letter table has four entry points that all have to agree, and until now they did
 * not: two of them indexed the table transposed, which for the last column read past its
 * end. Nothing called any of them, so the simulator kept a second copy of the letters
 * instead - which is the duplication this pins down as unnecessary.
 */
TEST(DisplayTest, CharacterLookup) {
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

namespace {

// Whether the pixel at `column` and `row` is a letter of some word, which is what ClearWords()
// turns off and what it has to leave alone otherwise.
bool IsPixelOfAWord(uint8_t column, uint8_t row) {
  for (uint8_t id{utl::to_underlying(display_words::WordIdType::kEs)};
       id < display_words::kNumberOfWords; id++) {
    DisplayWord const word{
        display_words::GetDisplayWord(static_cast<display_words::WordIdType>(id))};
    if ((word.GetRow() == row) && (column >= word.GetColumn()) &&
        (column < (word.GetColumn() + word.GetLength()))) {
      return true;
    }
  }
  return false;
}

// How many letters of the word are lit: all of them for a word that is shown, none for one
// that is cleared, and anything in between for a clear that stopped half-way.
uint8_t LitLettersOf(display_words::WordIdType word_id) {
  DisplayWord const word{display_words::GetDisplayWord(word_id)};
  uint8_t lit{0u};

  for (uint8_t letter{0u}; letter < word.GetLength(); letter++) {
    if (Display::GetInstance().GetPixel(static_cast<uint8_t>(word.GetColumn() + letter),
                                        word.GetRow())) {
      lit++;
    }
  }
  return lit;
}

}  // namespace

/*
 * The writers and readers of the display that nothing in the firmware calls: they are kept, as
 * the rest of its interface is, so they are run here.
 */
TEST(DisplayTest, WordsAreClearedOneOrAll) {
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

TEST(DisplayTest, PixelRowsAndColumnsAreWritten) {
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

TEST(DisplayTest, PixelByIndexTogglesAndReads) {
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

TEST(DisplayTest, EveryWordLiesOnTheGrid) {
  // SetWord() and ClearWord() write the letters of a word without asking whether each lies on
  // the grid; this is what lets them.
  for (uint8_t id{utl::to_underlying(display_words::WordIdType::kEs)};
       id < display_words::kNumberOfWords; id++) {
    DisplayWord const word{
        display_words::GetDisplayWord(static_cast<display_words::WordIdType>(id))};
    EXPECT_TRUE((word.GetRow() < DISPLAY_NUMBER_OF_ROWS) &&
                ((word.GetColumn() + word.GetLength()) <= DISPLAY_NUMBER_OF_COLUMNS))
        << "every letter of every word must lie on the grid";
  }
}

TEST(DisplayTest, InitTurnsEveryPixelOff) {
  Display& display{Display::GetInstance()};

  display.SetWord(display_words::WordIdType::kEs);
  display.Init();
  EXPECT_TRUE(display.IsCleared()) << "the display must be dark after Init()";
  EXPECT_EQ(display.GetState(), Display::StateType::kInit) << "and initialised";
}

/*
 * A pixel past the grid and a column past the last one, which read as dark: every reader used to
 * come in two forms, and the second one read the buffer at whatever index it was handed. There is
 * one form of each now, and it checks.
 */
TEST(DisplayTest, ReadsAPixelPastTheGridAsDark) {
  Display const& display{Display::GetInstance()};

  EXPECT_FALSE(display.GetPixel(DISPLAY_NUMBER_OF_PIXELS))
      << "a display pixel past the last one must read as dark";
  EXPECT_FALSE(display.GetPixel(DISPLAY_NUMBER_OF_COLUMNS, 0u))
      << "and so must a column past the last one";
}

/*
 * The writers lost their second form entirely: what is left answers, and a caller with nothing to
 * do with the answer ignores it. So an index past the end changes nothing.
 */
TEST(DisplayTest, RefusesAWritePastTheGrid) {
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

// The pixels of a row and of a column, both bit orders, and a row and a column off the grid.
TEST(DisplayTest, ReadsTheLitPixelsOfARowAndAColumn) {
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
