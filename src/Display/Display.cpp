// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the display does itself: brightness, colour, current limit, words and pixels.
 */

#include "Display.h"

#include "DisplayWord.h"
#include "Pixel.h"
#include "utl/bit.h"
#include "utl/min_max.h"
#include "utl/utility.h"

void Display::Init() {
  Clear();
  GetPixels().Init(DISPLAY_DATA_PIN);
  state_ = StateType::kInit;
}

void Display::SetBrightness(uint8_t brightness) {
  /* Only the wish is stored here, what reaches the LEDs is CalcBrightness() */
  brightness_.SetBrightness(brightness);
  ApplyBrightness();
}

void Display::ApplyBrightness() {
  uint8_t const brightness{brightness_.CalcBrightness()};

  /*
   * Nothing to rewrite while the calculated value stays put, which is the normal case: only
   * the automatic makes it move on its own. Without this check the task would rewrite
   * every lit pixel on every run.
   */
  if (brightness != applied_brightness_) {
    applied_brightness_ = brightness;
#if !DISPLAY_USE_PIXELS_DIMMING
    ApplyColor();
#endif
  }

  /*
   * On every run, because what the cap depends on moves without the setting moving: a clock
   * face that lights more letters than the last one draws more current at the same
   * brightness. This task is the only place that notices.
   */
  ApplyCurrentLimit();
}

/*
 * The dimmed color is derived from the color and the brightness, and what the pixels carry
 * is the dimmed one - so a write to either invalidates both. ApplyBrightness() above has
 * always done this for its own half; the color setters did not, which left a color change
 * invisible until the brightness happened to move, redraw or no redraw.
 *
 * Where the strip does the dimming there is no dimmed copy to derive, but the pixels still
 * carry the previous color. This used to do nothing there, on the reasoning that the next
 * redraw would pick the new one up - and nothing redraws a clock face between two minutes,
 * so a color change, and every step of the color cycle, waited for the time to move.
 */
void Display::ApplyColor() {
#if !DISPLAY_USE_PIXELS_DIMMING
  color_.DimmColors(applied_brightness_);
#endif

  // Pixels in colours of their own do not carry the display's, neither the previous nor this one.
  if (own_colors_channel_sum_ != 0u) {
    return;
  }

  /* The pixels already on the display still carry the previous color */
  for (IndexType index{0}; index < DISPLAY_NUMBER_OF_PIXELS; index++) {
    if (GetPixel(index)) {
      SetPixel(index);
    }
  }
}

/*
 * The colour reaches the pixels, and then the cap is recomputed for it: white at the same
 * brightness draws three times what amber does, so a colour change moves the current as much
 * as a brightness change and must not wait for the next task run to be noticed.
 */
void Display::ApplyColorAndCurrentLimit() {
  ApplyColor();
  ApplyCurrentLimit();
}

/*
 * Counted from the strip's buffer rather than kept as a running total beside it. The
 * animations and SetPixel() write there directly, so a counter would be the copy that
 * falls behind - the same argument persistence::Gather() is built on. One pass over the
 * display per task run, next to the pass ApplyColor() already makes.
 */
uint8_t Display::GetNumberOfLitPixels() const {
  static_assert(DISPLAY_NUMBER_OF_PIXELS <= 255u,
                "Display: a larger display needs a wider lit count");
  uint8_t count{0u};

  for (IndexType index{0u}; index < DISPLAY_NUMBER_OF_PIXELS; index++) {
    if (GetPixel(index)) {
      count++;
    }
  }
  return count;
}

/*
 * Built from the colour and a count rather than from the pixel values, and that is not a
 * shortcut: which dimming path is compiled decides whether the buffer holds the dimmed colour
 * or the plain one, and only the plain one says what the strip would draw at full brightness.
 * Every lit pixel carries the same colour, so a count is all the buffer has to give. Where pixels
 * have colours of their own, each is counted with the brightest of them.
 *
 * An upper bound on purpose. SetPixel() with its own brightness leaves a pixel dimmer than
 * the colour, and a limiter that guessed low would be one that does not protect.
 *
 * The colour it asks for is the one being *shown*, not the one that was set: with the colour
 * cycle running those are different, and reading the setting would let a saturated hue on the
 * strip be budgeted as whatever pale colour happens to be stored underneath it - which is a
 * guess in the one direction this must never guess.
 */
uint8_t Display::GetCurrentLimit() const {
  uint16_t const channel_sum{(own_colors_channel_sum_ != 0u) ? own_colors_channel_sum_
                                                             : GetChannelSumToShow()};

  return display_current_limit::ToBrightnessLimit(DISPLAY_NUMBER_OF_PIXELS, GetNumberOfLitPixels(),
                                                  channel_sum);
}

uint16_t Display::GetChannelSumToShow() const {
  Pixel const shown{color_.GetColorToShow()};
  return display_current_limit::ToChannelSum(shown.GetRed(), shown.GetGreen(), shown.GetBlue());
}

// A pixel in the display's colour among those with one of their own, as command 10 lights one.
void Display::CountColorOfDisplay() {
  if (own_colors_channel_sum_ != 0u) {
    own_colors_channel_sum_ = utl::Max(own_colors_channel_sum_, GetChannelSumToShow());
  }
}

uint8_t Display::GetMasterToWrite() const {
#if DISPLAY_USE_PIXELS_DIMMING
  // The strip does all of the dimming, so its master carries the brightness and the cap at once.
  return utl::Min(applied_brightness_, GetCurrentLimit());
#else
  return GetCurrentLimit();
#endif
}

/*
 * The cap rides on the strip's own master rather than on the colour written into the buffer,
 * and that placement is the whole reason this is cheap. Where the colour does the dimming, the
 * buffer keeps the colour somebody asked for at the brightness they asked for, and the master
 * says how much of it the supply lets out; where the strip does, the buffer keeps the plain
 * colour, and the master carries both. So a cap that moves needs no redraw, and a clock face
 * restored after a full display comes back at the brightness it had rather than at the one the full
 * display was held to.
 *
 * Writing the master marks the frame dirty, which is why the remembered value is compared
 * first: without that, every task run would queue a transmission that changes nothing.
 */
void Display::ApplyCurrentLimit() {
  // Off stays off - the master is also what Disable() uses. Enable() asks for the cap again
  // on its way back, so nothing is lost by leaving it alone here.
  if (!enabled_) {
    return;
  }

  uint8_t const master{GetMasterToWrite()};

  if (master == applied_master_) {
    return;
  }
  applied_master_ = master;
  GetPixels().SetBrightness(master);
}

/*
 * What Enable() uses instead of EnablePixels(). The remembered value is set from the same
 * computation that is written, so the guard in ApplyCurrentLimit() agrees with the strip
 * afterwards.
 */
void Display::ResumeAtCurrentLimit() {
  applied_master_ = GetMasterToWrite();
  GetPixels().SetBrightness(applied_master_);
}

utl::Status Display::SetWord(WordIdType word_id, uint8_t max_length) {
  if (word_id >= WordIdType::kNumberOfWords) {
    return utl::IndexError::kOutOfRange;
  }
  DisplayWord const word{display_words::GetDisplayWord(word_id)};
  uint8_t const word_length{word.GetLength()};
  bool const whole{(max_length == kWordLengthUnlimited) || (max_length >= word_length)};
  uint8_t const length{whole ? word_length : max_length};

  // Every letter of a word of the table lies on the grid, as TestEveryWordLiesOnTheGrid checks,
  // so none of the writes can fail, and none is asked.
  for (IndexType index{0}; index < length; index++) {
    SetPixel(word.GetColumn() + index, word.GetRow());
  }
  return utl::Status::Ok();
}

utl::Status Display::ClearWord(WordIdType word_id) {
  if (word_id >= WordIdType::kNumberOfWords) {
    return utl::IndexError::kOutOfRange;
  }
  DisplayWord const word{display_words::GetDisplayWord(word_id)};

  // As in SetWord(): every letter of a word lies on the grid.
  for (IndexType index{0}; index < word.GetLength(); index++) {
    ClearPixel(word.GetColumn() + index, word.GetRow());
  }
  return utl::Status::Ok();
}

void Display::ClearWords() {
  for (uint_fast8_t i{utl::to_underlying(WordIdType::kEs)}; i < display_words::kNumberOfWords;
       i++) {
    ClearWord(static_cast<WordIdType>(i));
  }
}

utl::Result<Display::PixelValueType> Display::GetPixelAt(IndexType index) const {
  uint8_t const column{IndexToColumn(index)};
  uint8_t const row{IndexToRow(index)};
  return GetPixelAt(column, row);
}

Display::PixelValueType Display::GetPixel(IndexType index) const {
  uint8_t const column{IndexToColumn(index)};
  uint8_t const row{IndexToRow(index)};
  return GetPixel(column, row);
}

utl::Result<Display::PixelValueType> Display::GetPixelAt(uint8_t column, uint8_t row) const {
  if (!IsColumnAndRowValid(column, row)) {
    return utl::IndexError::kOutOfRange;
  }
  return GetPixel(column, row);
}

Display::PixelValueType Display::GetPixel(uint8_t column, uint8_t row) const {
  if (!IsColumnAndRowValid(column, row)) {
    return false;
  }

  Pixel const pixel{GetPixels().GetPixel(ToIndex(column, row))};

  /* Pixel is only off when all colors are zero */
  return (pixel.GetRed() != 0u) || (pixel.GetGreen() != 0u) || (pixel.GetBlue() != 0u);
}

utl::Status Display::SetPixel(uint8_t column, uint8_t row) {
  if (!IsColumnAndRowValid(column, row)) {
    return utl::IndexError::kOutOfRange;
  }

  CountColorOfDisplay();
  return GetPixels().SetPixel(ToIndex(column, row), GetColorToWrite());
}

Pixel Display::GetColorDimmed(uint8_t brightness) const {
  // The display color stays the only color, the brightness just dimms it. It comes
  // on top of the display brightness, which is already part of the color here.
  Pixel pixel_color{GetColorToWrite()};
  pixel_color.DimmPixel(brightness);

  return pixel_color;
}

utl::Status Display::SetPixel(uint8_t column, uint8_t row, uint8_t brightness) {
  if (!IsColumnAndRowValid(column, row)) {
    return utl::IndexError::kOutOfRange;
  }

  CountColorOfDisplay();
  return GetPixels().SetPixel(ToIndex(column, row), GetColorDimmed(brightness));
}

utl::Status Display::SetPixelInColor(uint8_t column, uint8_t row, Pixel color, uint8_t brightness) {
  if (!IsColumnAndRowValid(column, row)) {
    return utl::IndexError::kOutOfRange;
  }

  uint16_t const channel_sum{
      display_current_limit::ToChannelSum(color.GetRed(), color.GetGreen(), color.GetBlue())};
  own_colors_channel_sum_ = utl::Max(own_colors_channel_sum_, channel_sum);

#if DISPLAY_USE_PIXELS_DIMMING
  Pixel pixel_color{color};
#else
  Pixel pixel_color{DisplayColor::Dimm(color, applied_brightness_)};
#endif
  pixel_color.DimmPixel(brightness);
  return GetPixels().SetPixel(ToIndex(column, row), pixel_color);
}

utl::Status Display::SetPixel(IndexType index) {
  uint8_t const column{IndexToColumn(index)};
  uint8_t const row{IndexToRow(index)};
  return SetPixel(column, row);
}

utl::Status Display::ClearPixel(uint8_t column, uint8_t row) {
  if (!IsColumnAndRowValid(column, row)) {
    return utl::IndexError::kOutOfRange;
  }

  return GetPixels().ClearPixel(ToIndex(column, row));
}

utl::Status Display::ClearPixel(IndexType index) {
  uint8_t const column{IndexToColumn(index)};
  uint8_t const row{IndexToRow(index)};
  return ClearPixel(column, row);
}

utl::Status Display::TogglePixel(uint8_t column, uint8_t row) {
  if (!IsColumnAndRowValid(column, row)) {
    return utl::IndexError::kOutOfRange;
  }

  /*
   * The column and the row are what is toggled, not the index they map to: the serpentine
   * branch used to transform them into an index and hand that to functions which transform
   * it a second time, so on an odd row it toggled the pixel mirrored about the middle of
   * the display. Nothing showed it, because nothing here is built with the serpentine
   * wiring - and the same branch passed a pointer where a reference was expected, so it
   * would not have compiled if anything had.
   */
  return GetPixel(column, row) ? ClearPixel(column, row) : SetPixel(column, row);
}

utl::Status Display::TogglePixel(IndexType index) {
  uint8_t const column{IndexToColumn(index)};
  uint8_t const row{IndexToRow(index)};
  return TogglePixel(column, row);
}

utl::Result<Display::PixelRowType> Display::GetPixelRowAt(uint8_t row) const {
  if (row >= DISPLAY_NUMBER_OF_ROWS) {
    return utl::IndexError::kOutOfRange;
  }
  return GetPixelRow(row);
}

Display::PixelRowType Display::GetPixelRow(uint8_t row) const {
  utl::Bit<PixelRowType> pixel_row;

  for (uint_fast8_t column{0}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    pixel_row[static_cast<uint8_t>(column)] = GetPixel(static_cast<uint8_t>(column), row);
  }
  return pixel_row.value();
}

utl::Result<Display::PixelColumnType> Display::GetPixelColumnAt(uint8_t column) const {
  if (column >= DISPLAY_NUMBER_OF_COLUMNS) {
    return utl::IndexError::kOutOfRange;
  }
  return GetPixelColumn(column);
}

Display::PixelColumnType Display::GetPixelColumn(uint8_t column) const {
  utl::Bit<PixelColumnType> pixel_column;

  for (uint_fast8_t row{0}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    pixel_column[static_cast<uint8_t>(row)] = GetPixel(column, static_cast<uint8_t>(row));
  }
  return pixel_column.value();
}

utl::Status Display::SetPixelRow(uint8_t row, PixelRowType pixel_row) {
  if (row >= DISPLAY_NUMBER_OF_ROWS) {
    return utl::IndexError::kOutOfRange;
  }
  for (uint_fast8_t column{0}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    WritePixel(static_cast<uint8_t>(column), row,
               utl::Bit<PixelRowType>::ReadBit(pixel_row, static_cast<uint8_t>(column)));
  }
  return utl::Status::Ok();
}

utl::Status Display::SetPixelColumn(uint8_t column, PixelRowType pixel_column) {
  if (column >= DISPLAY_NUMBER_OF_COLUMNS) {
    return utl::IndexError::kOutOfRange;
  }
  for (uint_fast8_t row{0}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    WritePixel(column, static_cast<uint8_t>(row),
               utl::Bit<PixelRowType>::ReadBit(pixel_column, static_cast<uint8_t>(row)));
  }
  return utl::Status::Ok();
}

uint8_t Display::TransformToSerpentine(uint8_t column, uint8_t row) {
  // An odd row runs from right to left.
  uint8_t const column_in_row{utl::Bit<uint8_t>::ReadBit(row, 0u)
                                  ? static_cast<uint8_t>(DISPLAY_NUMBER_OF_COLUMNS - column - 1u)
                                  : column};
  return static_cast<uint8_t>((row * DISPLAY_NUMBER_OF_COLUMNS) + column_in_row);
}

uint8_t Display::TransformToSerpentine(IndexType index) {
  uint8_t const column{IndexToColumn(index)};
  uint8_t const row{IndexToRow(index)};

  return TransformToSerpentine(column, row);
}
