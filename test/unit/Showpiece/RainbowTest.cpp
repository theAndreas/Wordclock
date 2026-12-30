// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The rainbow: its hues, how they move, and that they are its own.

#include "Rainbow.h"

#include <gtest/gtest.h>

#include "ColorCycle.h"
#include "Display.h"
#include "Pixels.h"
#include "Showpiece.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Showpiece/RainbowFixture.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the first step lights every pixel, red in the upper left corner and each diagonal in
 * one hue, another than the next.
 */
TEST_F(RainbowTest, GivesEachDiagonalItsHue) {
  StartFromADefaultDisplay();
  Showpiece& showpiece{Showpiece::GetInstance()};

  showpiece.Start(Showpiece::PieceType::kRainbow);
  EXPECT_EQ(CountLit(TakeSteps(showpiece, 1).back()), DISPLAY_NUMBER_OF_PIXELS)
      << "no pixel may stay dark";
  PixelBufferType const pixels{ReadPixels()};

  Pixel const corner{pixels[0u]};
  EXPECT_TRUE((corner.GetRed() > 0u) && (corner.GetGreen() == 0u) && (corner.GetBlue() == 0u))
      << "the first hue is red";
  EXPECT_EQ(ColourAt(pixels, 5u, 0u), ColourAt(pixels, 0u, 5u)) << "a diagonal has one hue";
  EXPECT_NE(ColourAt(pixels, 5u, 0u), ColourAt(pixels, 6u, 0u)) << "and the next another";
  showpiece.Stop();
}

/*!
 * Test that the hues move a pixel a step towards the lower right, and start over with a new start.
 */
TEST_F(RainbowTest, MovesItsHuesAPixelAStep) {
  StartFromADefaultDisplay();
  Showpiece& showpiece{Showpiece::GetInstance()};

  showpiece.Start(Showpiece::PieceType::kRainbow);
  static_cast<void>(TakeSteps(showpiece, 1));
  PixelBufferType const first{ReadPixels()};
  static_cast<void>(TakeSteps(showpiece, 1));
  PixelBufferType const second{ReadPixels()};
  EXPECT_EQ(ColourAt(second, 4u, 3u), ColourAt(first, 3u, 3u)) << "a hue moves to the right";
  EXPECT_EQ(ColourAt(second, 10u, 9u), ColourAt(first, 10u, 8u)) << "and down, into the corner too";
  EXPECT_NE(ColourAt(second, 0u, 0u), ColourAt(first, 0u, 0u)) << "and a new one comes in";

  showpiece.Start(Showpiece::PieceType::kRainbow);
  static_cast<void>(TakeSteps(showpiece, 1));
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), first)) << "a new start begins with red again";
  showpiece.Stop();
}

/*!
 * Test that a colour cycle that steps between two steps of the rainbow leaves its hues alone, and
 * that the clock face drawn after the rainbow follows the cycle again.
 */
TEST_F(RainbowTest, KeepsItsHuesFromTheColourCycle) {
  StartFromADefaultDisplay();
  Showpiece& showpiece{Showpiece::GetInstance()};
  ColorCycle& cycle{ColorCycle::GetInstance()};

  showpiece.Start(Showpiece::PieceType::kRainbow);
  static_cast<void>(TakeSteps(showpiece, 1));
  PixelBufferType const rainbow{ReadPixels()};
  cycle.SetIsActive(true);
  cycle.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), rainbow)) << "the cycle must not paint over it";

  showpiece.Stop();
  PixelBufferType const face{DrawClockFace(10u, 0u)};
  cycle.SetIsActive(false);
  EXPECT_FALSE(ArePixelsEqual(ReadPixels(), face)) << "the clock face must follow the colour again";
}

}  // namespace
