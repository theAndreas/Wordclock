// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The rockets of the fireworks: how they rise, burst and follow one another.

#include "Fireworks.h"

#include <gtest/gtest.h>

#include <vector>

#include "ColorCycle.h"
#include "Display.h"
#include "Pixels.h"
#include "Showpiece.h"
#include "test/support/clock_face.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the first rocket rises in the middle, a row a step up to the third row, and takes the
 * clock face off the display with its first step.
 */
TEST(FireworksTest, RisesFromTheBottom) {
  Showpiece& showpiece{Showpiece::GetInstance()};
  DrawClockFace(10u, 0u);

  showpiece.Start(Showpiece::PieceType::kFireworks);
  std::vector<PictureType> const steps = TakeSteps(showpiece, 8);

  EXPECT_EQ(steps[0], (PictureType{"...........", "...........", "...........", "...........",
                                   "...........", "...........", "...........", "...........",
                                   "...........", ".....#....."}))
      << "the first step shows the rocket on the ground, and nothing of the clock face";
  EXPECT_EQ(steps[7], (PictureType{"...........", "...........", ".....#.....", "...........",
                                   "...........", "...........", "...........", "...........",
                                   ".#.........", "..........."}))
      << "after eight it is at its height, and the second one has set off";
  showpiece.Stop();
}

/*!
 * Test that the ring of sparks grows by a pixel a step, breaks up from the third on, and is cut
 * off at the edge of the display. The second rocket rises beside it in the second column.
 */
TEST(FireworksTest, BurstsIntoAGrowingRing) {
  Showpiece& showpiece{Showpiece::GetInstance()};

  showpiece.Start(Showpiece::PieceType::kFireworks);
  std::vector<PictureType> const steps = TakeSteps(showpiece, 11);

  EXPECT_EQ(steps[8], (PictureType{"...........", "....###....", "....#.#....", "....###....",
                                   "...........", "...........", "...........", ".#.........",
                                   "...........", "..........."}))
      << "the ring starts around the place of the burst";
  EXPECT_EQ(steps[9], (PictureType{"....###....", "...#...#...", "...#...#...", "...#...#...",
                                   "....###....", "...........", ".#.........", "...........",
                                   "...........", "..........."}))
      << "and grows by a pixel";
  EXPECT_EQ(steps[10], (PictureType{"...#...#...", "..#.....#..", "...........", "..#.....#..",
                                    "...#...#...", ".#..#.#....", "...........", "...........",
                                    "...........", "..........."}))
      << "then every other spark is gone, and what lies above the display is cut off";
  showpiece.Stop();
}

/*!
 * Test that the sparks fade: read off the strip's buffer, as a picture shows only lit or not. The
 * pixel is one of the ring in the step it is read in.
 */
TEST(FireworksTest, FadesItsSparks) {
  StartFromADefaultDisplay();
  Showpiece& showpiece{Showpiece::GetInstance()};

  showpiece.Start(Showpiece::PieceType::kFireworks);
  static_cast<void>(TakeSteps(showpiece, 9));
  auto const first{Pixels::GetInstance().GetPixel(Display::ColumnAndRowToIndex(5u, 1u)).GetRed()};
  static_cast<void>(TakeSteps(showpiece, 2));
  auto const third{Pixels::GetInstance().GetPixel(Display::ColumnAndRowToIndex(3u, 0u)).GetRed()};
  static_cast<void>(TakeSteps(showpiece, 1));
  auto const fourth{Pixels::GetInstance().GetPixel(Display::ColumnAndRowToIndex(5u, 6u)).GetRed()};

  EXPECT_GT(first, third) << "the third ring must be darker than the first";
  EXPECT_GT(third, fourth) << "and the fourth darker again";
  EXPECT_GT(fourth, 0u) << "but still lit";
  showpiece.Stop();
}

/*!
 * Test that a rocket whose sparks are gone is followed by the next, which rises in another column,
 * and that a new start begins with the first one again.
 *
 * - Step 14, the first after the burst's last: the third rocket on the ground.
 * - Started anew in the middle of it: the first rocket on the ground, and no other.
 */
TEST(FireworksTest, SendsTheNextRocketUp) {
  Showpiece& showpiece{Showpiece::GetInstance()};

  showpiece.Start(Showpiece::PieceType::kFireworks);
  PictureType const next = TakeSteps(showpiece, 14).back();
  EXPECT_EQ(next[9], "......#....") << "the third rocket must rise beside the first one's column";

  showpiece.Start(Showpiece::PieceType::kFireworks);
  PictureType const anew = TakeSteps(showpiece, 1).back();
  EXPECT_EQ(anew[9], ".....#.....") << "a new start must begin with the first rocket";
  EXPECT_EQ(CountLit(anew), 1) << "and with nothing left of the others";
  showpiece.Stop();
}

/*!
 * Test that a colour cycle that steps while sparks fade does not light them up again, and that the
 * next step takes the cycle's colour, the rocket that rises beside them too.
 *
 * - The fourth ring in white, the cycle started: a spark as it was.
 * - The next step: a spark of the fifth ring and the rising rocket in the cycle's red, without
 *   blue.
 */
TEST(FireworksTest, KeepsItsSparksFadedFromTheColourCycle) {
  StartFromADefaultDisplay();
  Showpiece& showpiece{Showpiece::GetInstance()};
  ColorCycle& cycle{ColorCycle::GetInstance()};
  Pixels const& pixels{Pixels::GetInstance()};
  uint8_t const spark{Display::ColumnAndRowToIndex(5u, 6u)};

  showpiece.Start(Showpiece::PieceType::kFireworks);
  static_cast<void>(TakeSteps(showpiece, 12));
  uint8_t const faded{pixels.GetPixel(spark).GetRed()};
  EXPECT_GT(faded, 0u) << "the spark must be lit";
  cycle.ResetToDefaults();
  cycle.SetIsActive(true);
  EXPECT_EQ(pixels.GetPixel(spark).GetRed(), faded) << "the cycle must not light it up";

  static_cast<void>(TakeSteps(showpiece, 1));
  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    EXPECT_EQ(pixels.GetPixel(index).GetBlue(), 0u) << "the next step must be in the cycle's red";
  }
  cycle.SetIsActive(false);
  showpiece.Stop();
}

/*!
 * Test that the current limit counts the rocket that rises beside faded sparks at its full colour,
 * and not as faint as they are: it is never to guess low. In step 18 the rocket is drawn first and
 * the last sparks of the other one after it.
 *
 * - A budget cannot be reached by so few pixels, so the display is filled around them by hand: with
 *   every pixel lit, the cap is the one of a full white display.
 */
TEST(FireworksTest, CountsTheRocketBesideTheSparks) {
  StartFromADefaultDisplay();
  Display& display{Display::GetInstance()};
  Showpiece& showpiece{Showpiece::GetInstance()};

  display.Test();
  uint8_t const white_cap{Pixels::GetInstance().GetBrightness()};

  showpiece.Start(Showpiece::PieceType::kFireworks);
  static_cast<void>(TakeSteps(showpiece, 18));
  for (uint8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    for (uint8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (!display.GetPixel(column, row)) {
        EXPECT_TRUE(display.SetPixelInColor(column, row, Pixel(1u, 0u, 0u)).IsOk())
            << "on the grid";
      }
    }
  }
  display.ApplyBrightness();
  EXPECT_EQ(Pixels::GetInstance().GetBrightness(), white_cap) << "the rocket is as white as ever";
  showpiece.Stop();
}

/*!
 * Test that the last sparks go out on a display as dark as at night, where they would be as bright
 * as the rocket otherwise: at a brightness of 1 every pixel that is lit is at the lowest level.
 */
TEST(FireworksTest, LetsItsSparksGoOutOnADarkDisplay) {
  StartFromADefaultDisplay();
  Display& display{Display::GetInstance()};
  Showpiece& showpiece{Showpiece::GetInstance()};
  display.SetBrightnessUseGammaCorrection(false);
  display.SetBrightness(1u);

  showpiece.Start(Showpiece::PieceType::kFireworks);
  static_cast<void>(TakeSteps(showpiece, 13));
  PixelBufferType const output{ReadOutputPixels()};
  int lit{0};
  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    lit += IsPixelLit(output, index) ? 1 : 0;
  }
  EXPECT_EQ(lit, 1) << "the rising rocket alone must be lit";
  showpiece.Stop();
  StartFromADefaultDisplay();
}

}  // namespace
