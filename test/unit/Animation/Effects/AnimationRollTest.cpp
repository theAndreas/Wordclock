// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The roll, which reaches every shift of the display, in each of its four directions.

#include "AnimationRoll.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>

#include "Animations.h"
#include "Clock.h"
#include "Display.h"
#include "test/support/fixtures/unit/Animation/Effects/AnimationRollFixture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the roll goes right, left, down and up on the word changes of twelve hours, and that
 * every step of every roll shows the frame it should. The roll animation is what reaches the
 * vertical shifts in the firmware, and which of its four directions a word change takes is decided
 * by the time. A single time - all the case for every animation uses - is a single direction, so
 * this one goes through the five-minute steps of twelve hours. Which direction a roll took is read
 * off the frames rather than computed: the case is about the rolling, and it should not break when
 * the choice of direction is made differently.
 */
TEST_F(AnimationRollTest, RollsEveryWay) {
#if ANIMATIONS_SUPPORT_ROLL
  Animations& animations{Animations::GetInstance()};
  Clock::ModeType const clock_mode_before{Clock::GetInstance().GetMode()};
  std::array<bool, kNumberOfRolls> seen{};

  Clock::GetInstance().SetMode(Clock::ModeType::kWessi);
  animations.SetMode(Animations::ModeType::kFixed);

  for (uint8_t hour{0u}; hour < 12u; hour++) {
    for (uint8_t minute{0u}; minute < 60u; minute += 5u) {
      CheckRollOfWordChange(animations, hour, minute, seen);
    }
  }

  EXPECT_TRUE(seen[static_cast<uint8_t>(RollType::kRight)] &&
              seen[static_cast<uint8_t>(RollType::kLeft)])
      << "the roll must go right and left on some word change";
  EXPECT_TRUE(seen[static_cast<uint8_t>(RollType::kDown)] &&
              seen[static_cast<uint8_t>(RollType::kUp)])
      << "and down and up on some other";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
  Clock::GetInstance().SetMode(clock_mode_before);
  Display::GetInstance().Clear();
#endif
}

}  // namespace
