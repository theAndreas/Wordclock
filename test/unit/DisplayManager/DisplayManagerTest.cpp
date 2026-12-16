// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// When the display manager redraws the clock face.

#include "DisplayManager.h"

#include <gtest/gtest.h>

#include "Animations.h"
#include "Clock.h"
#include "Display.h"
#include "DisplayManagerError.h"
#include "OverlayError.h"
#include "Overlays.h"
#include "Pixels.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the latch redraws the display when the word set changes and leaves it alone when it
 * does not. `Pixels::IsDirty()` is what makes "left alone" observable at all - the buffer staying
 * equal would not tell a skipped redraw from one that rewrote the same words.
 *
 * - A task on a new word set: redrawn, some letters lit.
 * - A task later in the same five-minute step: not redrawn, the letters as they were.
 * - A task on the next step: redrawn, the letters changed.
 * - A task at the end of that step: not redrawn, the letters as they were.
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

/*!
 * Test that the procedures that act now rather than at the next word change do so, unless an
 * overlay shows. What makes them worth testing is the state they are asked for in: the display has
 * been written to by something that is not the clock, and nothing in the firmware takes it back -
 * the latch sees the same word set and leaves the letters alone, for up to five minutes.
 *
 * - The display test over a clock face and a task: the test still shown; a refresh: the clock face
 *   back.
 * - An animation started, then aborted: running, then idle, the clock face back.
 * - An overlay showing: a second overlay, a refresh and an animation refused.
 * - The overlay aborted and a task: the clock face back; a second abort refused.
 * - The overlay switched off: refused to start.
 */
TEST(DisplayManagerTest, ActsAtOnceOnAProcedureUnlessAnOverlayShows) {
  Clock::GetInstance().SetMode(Clock::ModeType::kWessi);
  Animations& animations{Animations::GetInstance()};
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kNone);

  DisplayManager& display_manager{DisplayManager::GetInstance()};
  Overlays& overlays{Overlays::GetInstance()};
  Display& display{Display::GetInstance()};

  PixelBufferType const clock_face{ShowClockFace(10u, 4u)};

  display.Test();
  EXPECT_FALSE(ArePixelsEqual(ReadPixels(), clock_face))
      << "the display test must reach the letters";
  display_manager.Task();
  EXPECT_FALSE(ArePixelsEqual(ReadPixels(), clock_face))
      << "a task inside the same word set must not undo the display test";
  EXPECT_TRUE(display_manager.RefreshClock().IsOk()) << "the clock must be refreshable";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), clock_face))
      << "the refresh must put the clock face back";

  animations.SetAnimation(FirstAnimation());
  EXPECT_TRUE(DisplayManager::StartAnimation().IsOk())
      << "the selected animation must start on demand";
  EXPECT_EQ(animations.GetState(), Animations::StateType::kPending)
      << "the started animation must be running";
  EXPECT_TRUE(display_manager.AbortAnimation().IsOk()) << "a running animation must be abortable";
  EXPECT_EQ(animations.GetState(), Animations::StateType::kIdle)
      << "the aborted animation must be idle";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), clock_face)) << "the abort must put the clock face back";
  animations.SetAnimation(Animations::AnimationIdType::kNone);

  // An overlay owns the display while it shows, so both clock procedures step aside
  // instead of drawing underneath it.
  overlays.SetDateIsActive(true);
  EXPECT_TRUE(overlays.ShowDateNow().IsOk()) << "an active overlay must start on demand";
  EXPECT_EQ(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "the started overlay must show";
  EXPECT_EQ(overlays.ShowDateNow(), OverlayError::kBusy)
      << "a second overlay must not start while one shows";
  EXPECT_EQ(display_manager.RefreshClock(), DisplayManagerError::kOverlayShowing)
      << "the clock must not be refreshed under an overlay";
  EXPECT_EQ(DisplayManager::StartAnimation(), DisplayManagerError::kOverlayShowing)
      << "no animation must start under an overlay";

  // Stands in for what the overlay's text draws, which needs the scheduler this test
  // does not run: what matters here is that the clock comes back over it.
  display_manager.Task();
  display.Test();

  EXPECT_TRUE(overlays.Abort().IsOk()) << "a showing overlay must be abortable";
  EXPECT_NE(overlays.GetState(), Overlays::OverlayType::StateType::kShow)
      << "the aborted overlay must stop showing";
  EXPECT_EQ(overlays.Abort(), OverlayError::kNoneShowing)
      << "aborting with no overlay showing must be refused";

  display_manager.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), clock_face))
      << "the end of an overlay must put the clock face back";

  overlays.SetDateIsActive(false);
  EXPECT_EQ(overlays.ShowDateNow(), OverlayError::kSwitchedOff)
      << "a switched-off overlay must not be started";
}

}  // namespace
