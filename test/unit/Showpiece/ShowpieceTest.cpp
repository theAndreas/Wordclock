// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The showpiece: when its piece runs, and that it runs the one it was started with.

#include "Showpiece.h"

#include <gtest/gtest.h>

#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/picture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that nothing is drawn until a piece is started, and nothing once it is stopped, which clears
 * the display: what is drawn next must not find the last picture.
 *
 * - A clock face, not started: left alone, by a step and by a stop.
 * - Started: drawn at the first step.
 * - Stopped: dark, and dark after another step.
 */
TEST(ShowpieceTest, RunsFromItsStartToItsStop) {
  Showpiece& showpiece{Showpiece::GetInstance()};
  DrawClockFace(10u, 0u);

  EXPECT_FALSE(showpiece.IsRunning()) << "the showpiece must wait for its start";
  showpiece.Stop();
  EXPECT_EQ(TakeSteps(showpiece, 1).back(), TenOClock()) << "and leave the clock face alone";

  showpiece.Start(Showpiece::PieceType::kFireworks);
  EXPECT_TRUE(showpiece.IsRunning()) << "the start must set it going";
  EXPECT_EQ(CountLit(TakeSteps(showpiece, 1).back()), 1) << "with the first rocket alone";

  showpiece.Stop();
  EXPECT_FALSE(showpiece.IsRunning()) << "the stop must end it";
  EXPECT_TRUE(Display::GetInstance().IsCleared()) << "and take its picture away";
  EXPECT_EQ(CountLit(TakeSteps(showpiece, 1).back()), 0) << "nor draw another";
}

/*!
 * Test that each piece is the one shown when it is started, told by its first step: a rocket alone,
 * every pixel lit, a heart. One started over another takes its place.
 */
TEST(ShowpieceTest, ShowsThePieceItIsStartedWith) {
  Showpiece& showpiece{Showpiece::GetInstance()};

  showpiece.Start(Showpiece::PieceType::kRainbow);
  EXPECT_EQ(CountLit(TakeSteps(showpiece, 1).back()), DISPLAY_NUMBER_OF_PIXELS)
      << "the rainbow lights every pixel";
  showpiece.Start(Showpiece::PieceType::kHeartbeat);
  EXPECT_EQ(TakeSteps(showpiece, 1).back()[2], ".####.####.") << "the heartbeat shows a heart";
  showpiece.Start(Showpiece::PieceType::kFireworks);
  EXPECT_EQ(CountLit(TakeSteps(showpiece, 1).back()), 1) << "the fireworks start with a rocket";
  showpiece.Stop();
}

}  // namespace
