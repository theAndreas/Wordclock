// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The rockets of the fireworks: how they rise, burst and follow one another.

#include "Fireworks.h"

#include <gtest/gtest.h>

#include <vector>

#include "Display.h"
#include "Pixels.h"
#include "test/support/clock_face.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the fireworks draw nothing until they are started and nothing once they are stopped,
 * where the display keeps the last step for the caller to draw over.
 */
TEST(FireworksTest, RunsFromItsStartToItsStop) {
  Fireworks& fireworks{Fireworks::GetInstance()};
  Display::GetInstance().Clear();

  EXPECT_FALSE(fireworks.IsRunning()) << "the fireworks must wait for their start";
  EXPECT_EQ(CountLit(TakeSteps(fireworks, 1).back()), 0) << "and draw nothing before it";

  fireworks.Start();
  EXPECT_TRUE(fireworks.IsRunning()) << "the start must set them going";
  PictureType const last_step = TakeSteps(fireworks, 3).back();
  EXPECT_EQ(CountLit(last_step), 1) << "with the first rocket alone";

  fireworks.Stop();
  EXPECT_FALSE(fireworks.IsRunning()) << "the stop must end them";
  EXPECT_EQ(TakeSteps(fireworks, 1).back(), last_step) << "and leave the display as it is";
}

/*!
 * Test that the first rocket rises in the middle, a row a step up to the third row, and takes the
 * clock face off the display with its first step.
 */
TEST(FireworksTest, RisesFromTheBottom) {
  Fireworks& fireworks{Fireworks::GetInstance()};
  DrawClockFace(10u, 0u);

  fireworks.Start();
  std::vector<PictureType> const steps = TakeSteps(fireworks, 8);

  EXPECT_EQ(steps[0], (PictureType{"...........", "...........", "...........", "...........",
                                   "...........", "...........", "...........", "...........",
                                   "...........", ".....#....."}))
      << "the first step shows the rocket on the ground, and nothing of the clock face";
  EXPECT_EQ(steps[7], (PictureType{"...........", "...........", ".....#.....", "...........",
                                   "...........", "...........", "...........", "...........",
                                   ".#.........", "..........."}))
      << "after eight it is at its height, and the second one has set off";
  fireworks.Stop();
}

/*!
 * Test that the ring of sparks grows by a pixel a step, breaks up from the third on, and is cut
 * off at the edge of the display. The second rocket rises beside it in the second column.
 */
TEST(FireworksTest, BurstsIntoAGrowingRing) {
  Fireworks& fireworks{Fireworks::GetInstance()};

  fireworks.Start();
  std::vector<PictureType> const steps = TakeSteps(fireworks, 11);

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
  fireworks.Stop();
}

/*!
 * Test that the sparks fade: read off the strip's buffer, as a picture shows only lit or not. The
 * pixel is one of the ring in the step it is read in.
 */
TEST(FireworksTest, FadesItsSparks) {
  StartFromADefaultDisplay();
  Fireworks& fireworks{Fireworks::GetInstance()};

  fireworks.Start();
  static_cast<void>(TakeSteps(fireworks, 9));
  auto const first{Pixels::GetInstance().GetPixel(Display::ColumnAndRowToIndex(5u, 1u)).GetRed()};
  static_cast<void>(TakeSteps(fireworks, 2));
  auto const third{Pixels::GetInstance().GetPixel(Display::ColumnAndRowToIndex(3u, 0u)).GetRed()};
  static_cast<void>(TakeSteps(fireworks, 1));
  auto const fourth{Pixels::GetInstance().GetPixel(Display::ColumnAndRowToIndex(5u, 6u)).GetRed()};

  EXPECT_GT(first, third) << "the third ring must be darker than the first";
  EXPECT_GT(third, fourth) << "and the fourth darker again";
  EXPECT_GT(fourth, 0u) << "but still lit";
  fireworks.Stop();
}

/*!
 * Test that a rocket whose sparks are gone is followed by the next, which rises in another column,
 * and that a new start begins with the first one again.
 *
 * - Step 14, the first after the burst's last: the third rocket on the ground.
 * - Started anew in the middle of it: the first rocket on the ground, and no other.
 */
TEST(FireworksTest, SendsTheNextRocketUp) {
  Fireworks& fireworks{Fireworks::GetInstance()};

  fireworks.Start();
  PictureType const next = TakeSteps(fireworks, 14).back();
  EXPECT_EQ(next[9], "......#....") << "the third rocket must rise beside the first one's column";

  fireworks.Start();
  PictureType const anew = TakeSteps(fireworks, 1).back();
  EXPECT_EQ(anew[9], ".....#.....") << "a new start must begin with the first rocket";
  EXPECT_EQ(CountLit(anew), 1) << "and with nothing left of the others";
  fireworks.Stop();
}

}  // namespace
