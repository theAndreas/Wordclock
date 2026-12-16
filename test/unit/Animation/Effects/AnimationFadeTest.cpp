// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the fade dims the display on its way, and leaves the brightness setting alone.

#include "AnimationFade.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include "Animations.h"
#include "Display.h"
#include "Pixels.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the fade dims the display on the way, comes back to full brightness, and leaves the
 * brightness setting alone. The dimming is the fade's own promise, which the display it leaves
 * behind cannot show. It used to count a brightness nobody applied - the variable went down and up
 * and reached no pixel - so the animation was a pause with a hard change at the end of it. The
 * other half of this is what it must not touch: the brightness setting, which is what Persistence
 * writes to the store. A fade that dimmed by turning the setting down would save its own half-way
 * value as what the user asked for.
 *
 * - 64 steps in: less light at the output than before.
 * - At its end: the new time at full brightness, and the setting as it was.
 */
TEST(AnimationFadeTest, DimsOnTheWayAndComesBack) {
  Animations& animations{Animations::GetInstance()};
  Display& display{Display::GetInstance()};
  // How much light the whole display is putting out, which is what a fade changes and a
  // redraw does not.
  auto const total_intensity{[](PixelBufferType const& pixels) -> uint32_t {
    uint32_t total{0u};

    for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
      total += pixels[index].GetRed();
      total += pixels[index].GetGreen();
      total += pixels[index].GetBlue();
    }
    return total;
  }};

  // The case measures what reaches the output.
  StartFromADefaultDisplay();
  PixelBufferType const target{DrawClockFace(10u, 35u)};
  uint8_t const brightness_before{display.GetBrightness()};

  DrawClockFace(10u, 4u);
  // As the next task would: the current limit follows the letters that are lit, and until now
  // those were what the case before left on the display.
  display.ApplyBrightness();
  uint32_t const intensity_before{total_intensity(ReadOutputPixels())};

  animations.SetAnimation(Animations::AnimationIdType::kFade);
  animations.SetTime(10u, 35u);

  // Far enough in to be measurable, far short of the swap: the level counts down one per
  // task from 255.
  for (int tick{0}; tick < 64; tick++) {
    animations.Task(true);
  }
  /*
   * At the output, because that is where the dimming is in both configurations: in the
   * colour's dimmed copy, or in the strip's master where the strip does the dimming and the
   * buffer keeps every colour at full strength.
   */
  EXPECT_LT(total_intensity(ReadOutputPixels()), intensity_before)
      << "the fade must dim what is on the display";

  int ticks{0};
  while ((animations.GetState() == Animations::StateType::kPending) && (ticks < 5000)) {
    animations.Task(true);
    ticks++;
  }

  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "the fade must come back to full brightness";
  EXPECT_EQ(display.GetBrightness(), brightness_before)
      << "the fade must leave the brightness setting alone";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

}  // namespace
