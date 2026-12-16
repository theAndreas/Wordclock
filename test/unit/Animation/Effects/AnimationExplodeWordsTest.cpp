// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// How explode words takes the words apart that it finds on the display.

#include "AnimationExplodeWords.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include "Animations.h"
#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that explode words on a dark display lights its first word on its first step, and ends on
 * the time. It used to start on a word of no length, and nothing was lit until that had travelled
 * for nothing.
 */
TEST(AnimationExplodeWordsTest, LightsItsFirstWordOnADarkDisplay) {
  Animations& animations{Animations::GetInstance()};
  PixelBufferType const target{DrawClockFace(10u, 35u)};

  Display::GetInstance().Clear();
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kExplodeWords);
  animations.SetTime(10u, 35u);
  animations.Task(true);
  EXPECT_TRUE(IsAnyPixelLit(ReadPixels()))
      << "explode words must light its first word at once on a dark display";

  RunAnimationToItsEnd();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "and end on the time";
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that explode words ends a word at the end of its row: of two pixels lit at the end of the
 * centre row and one at the start of the row below, one step towards the centre moves the two one
 * column left and leaves the third where it was.
 * Explode words takes a word for the pixels lit in a row from where it finds one, and used to count
 * them on by index past the end of the row, into the next. The last two pixels of the centre row
 * and the first of the row below made a word of three, which travelled with a pixel of its own that
 * had never been lit there. This case fails rather than hangs without the fix; the next one hangs.
 */
TEST(AnimationExplodeWordsTest, TakesAWordToTheEndOfItsRow) {
  Animations& animations{Animations::GetInstance()};
  Display& display{Display::GetInstance()};
  uint8_t constexpr kLastColumn{DISPLAY_NUMBER_OF_COLUMNS - 1u};
  uint8_t constexpr kRow{AnimationExplodeWords::kRowCenter};
  uint8_t constexpr kRowBelow{kRow + 1u};

  display.Clear();
  display.SetPixel(kLastColumn - 1u, kRow);
  display.SetPixel(kLastColumn, kRow);
  display.SetPixel(0u, kRowBelow);
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kExplodeWords);
  animations.SetTime(10u, 35u);
  animations.Task(true);

  // One step towards the centre: the word of two stands one column further left.
  uint8_t lit_in_row{0u};
  for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    if (display.GetPixel(column, kRow)) {
      lit_in_row++;
    }
  }
  EXPECT_TRUE((lit_in_row == 2u) && display.GetPixel(kLastColumn - 2u, kRow) &&
              display.GetPixel(kLastColumn - 1u, kRow) && display.GetPixel(0u, kRowBelow))
      << "explode words must end a word at the end of its row";

  RunAnimationToItsEnd();
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that explode words clears a display with every pixel lit and ends on the time: the bug of
 * the case before, with every pixel lit as the display test leaves it, and the way the fuzzer found
 * it, through the pixel command. The first word, from the start of the centre row, was 55 long. Its
 * centre column lay below 0 and wrapped round to 234 in a byte, so it travelled to the right, and
 * from column 201 on the loop that toggles it counted a byte towards 256, which it never reaches.
 * The clock hung in that one step, and without the fix this test hangs with it.
 */
TEST(AnimationExplodeWordsTest, ClearsADisplayWithEveryPixelLit) {
  Animations& animations{Animations::GetInstance()};
  Display& display{Display::GetInstance()};
  PixelBufferType const target{DrawClockFace(10u, 35u)};

  for (uint8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      display.SetPixel(column, row);
    }
  }
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kExplodeWords);
  animations.SetTime(10u, 35u);

  RunAnimationToItsEnd();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target))
      << "explode words must clear a display with every pixel lit and end on the time";
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

}  // namespace
