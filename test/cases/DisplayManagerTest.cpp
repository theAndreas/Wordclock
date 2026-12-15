// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// When the display manager redraws the clock face.

#include "DisplayManager.h"

#include <gtest/gtest.h>

#include "Animations.h"
#include "Clock.h"
#include "Pixels.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

/*
 * The latch itself: the display is redrawn when the word set changes and left alone
 * when it does not. Pixels::IsDirty() is what makes "left alone" observable at all - the
 * buffer staying equal would not tell a skipped redraw from one that rewrote the same
 * words.
 */
TEST(DisplayManagerTest, RedrawsOnAWordChangeOnly) {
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

}  // namespace
