// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the flicker, which switches the display off and on, leaves it as it found it.

#include "AnimationFlicker.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include "Animations.h"
#include "Display.h"
#include "DisplayManager.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that a finished flicker leaves the display switched on, asked at the output rather than at
 * the buffer, which is where the bug hid - the words are in the buffer either way, and every
 * existing check looked there. The flicker makes its effect by switching the display off and on,
 * and it used to end on an off: the toggle happens before the decision to stop, so the last one
 * always darkened.
 */
TEST(AnimationFlickerTest, LeavesTheDisplayOnWhenItEnds) {
  Display& display{Display::GetInstance()};
  Animations& animations{Animations::GetInstance()};

  display.Enable();
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kFlicker);

  ShowClockFace(10u, 0u);
  SetTime(10u, 5u, 0u);
  DisplayManager::GetInstance().Task();
  /* Well past the flicker's own count, so the animation has certainly finished. */
  for (uint8_t tick{0u}; tick < 64u; tick++) {
    animations.Task(true);
  }

  EXPECT_TRUE(IsAnyOutputPixelLit()) << "a finished flicker must leave the display switched on";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that a display switched off - by hand, or by the night switch - stays off through the
 * flicker. Its Init() and every other step switched the display on, and Init() runs whenever it is
 * selected or picked; at night the night switch then gave the supply back as well.
 *
 * - Select the flicker with the display off: still off.
 * - Run it to its end: never on.
 */
TEST(AnimationFlickerTest, LeavesADarkDisplayDark) {
  Display& display{Display::GetInstance()};
  Animations& animations{Animations::GetInstance()};

  DrawClockFace(10u, 4u);
  display.Disable();
  animations.SetMode(Animations::ModeType::kFixed);
  animations.SetAnimation(Animations::AnimationIdType::kFlicker);
  EXPECT_FALSE(display.IsEnabled()) << "selecting the flicker must leave a dark display dark";

  animations.SetTime(10u, 35u);
  bool ever_enabled{false};
  while (animations.GetState() == Animations::StateType::kPending) {
    animations.Task(true);
    ever_enabled = ever_enabled || display.IsEnabled();
  }
  EXPECT_TRUE(!ever_enabled && !display.IsEnabled())
      << "the flicker must not switch a dark display on";

  display.Enable();
  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

}  // namespace
