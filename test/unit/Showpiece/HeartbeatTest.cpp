// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The heartbeat: its two hearts and the steps of a beat.

#include "Heartbeat.h"

#include <gtest/gtest.h>

#include <cstddef>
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
 * Test that a beat is two pulses of the large heart with the small one between them, then the small
 * one up to the next beat, which is the same.
 */
TEST(HeartbeatTest, BeatsInTwoPulses) {
  Showpiece& showpiece{Showpiece::GetInstance()};
  DrawClockFace(10u, 0u);
  PictureType const large{"...........", "..##...##..", ".####.####.", ".#########.",
                          ".#########.", "..#######..", "...#####...", "....###....",
                          ".....#.....", "..........."};
  PictureType const small{"...........", "...........", "...........", "...##.##...",
                          "...#####...", "....###....", ".....#.....", "...........",
                          "...........", "..........."};

  showpiece.Start(Showpiece::PieceType::kHeartbeat);
  std::vector<PictureType> const steps = TakeSteps(showpiece, 9);

  EXPECT_EQ(steps[0], large) << "the first pulse, with nothing left of the clock face";
  EXPECT_EQ(steps[1], small) << "the heart shrinks between the two";
  EXPECT_EQ(steps[2], large) << "the second pulse";
  for (std::size_t step{3u}; step < 8u; step++) {
    EXPECT_EQ(steps[step], small) << "the rest, step " << step;
  }
  EXPECT_EQ(steps[8], large) << "the next beat";
  showpiece.Stop();
}

/*!
 * Test that the heart is bright in a pulse and dim in the rest: read off the strip's buffer at a
 * pixel of both hearts.
 */
TEST(HeartbeatTest, DimsBetweenTheBeats) {
  StartFromADefaultDisplay();
  Showpiece& showpiece{Showpiece::GetInstance()};
  uint8_t const index{Display::ColumnAndRowToIndex(5u, 4u)};

  showpiece.Start(Showpiece::PieceType::kHeartbeat);
  static_cast<void>(TakeSteps(showpiece, 1));
  uint8_t const pulse{Pixels::GetInstance().GetPixel(index).GetRed()};
  static_cast<void>(TakeSteps(showpiece, 7));
  uint8_t const rest{Pixels::GetInstance().GetPixel(index).GetRed()};

  EXPECT_GT(pulse, rest) << "the rest must be darker than the pulse";
  EXPECT_GT(rest, 0u) << "but the heart still lit";
  showpiece.Stop();
}

/*!
 * Test that a colour cycle that steps while the heart rests leaves it dim, as the pulses would be
 * lost otherwise, and that the next step takes the cycle's colour.
 *
 * - The rest of a white heart, the cycle started: the pixel as it was.
 * - The next step: the heart in the cycle's red, without blue.
 */
TEST(HeartbeatTest, KeepsItsPulsesFromTheColourCycle) {
  StartFromADefaultDisplay();
  Showpiece& showpiece{Showpiece::GetInstance()};
  ColorCycle& cycle{ColorCycle::GetInstance()};
  Pixels const& pixels{Pixels::GetInstance()};
  uint8_t const index{Display::ColumnAndRowToIndex(5u, 4u)};

  showpiece.Start(Showpiece::PieceType::kHeartbeat);
  static_cast<void>(TakeSteps(showpiece, 7));
  uint8_t const rest{pixels.GetPixel(index).GetRed()};
  cycle.ResetToDefaults();
  cycle.SetIsActive(true);
  EXPECT_EQ(pixels.GetPixel(index).GetRed(), rest) << "the cycle must not light the rest up";

  static_cast<void>(TakeSteps(showpiece, 1));
  EXPECT_EQ(pixels.GetPixel(index).GetBlue(), 0u) << "the next step must be in its red";
  EXPECT_EQ(pixels.GetPixel(index).GetRed(), rest) << "and as dim";
  cycle.SetIsActive(false);
  showpiece.Stop();
}

}  // namespace
