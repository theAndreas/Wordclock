// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// How the colour dims each of its channels with the brightness.

#include "DisplayColor.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include "Pixel.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the colour's dimming scales every channel at every brightness, never to 0 for a lit
 * one, and keeps the configured colour. It runs only where the colour does the dimming: where the
 * strip does it, `DisplayColor` keeps no dimmed copy, and what this would check is the strip's
 * master.
 *
 * - Every grey at every brightness: each channel scaled, a lit one to 1 at least.
 * - A pure red at the lowest brightness: its red at the minimum, and at any brightness no green or
 *   blue gained.
 */
TEST(DisplayColorTest, DimsEveryChannelWithoutDarkeningALitOne) {
#if DISPLAY_COLOR_SUPPORT_DIMMING
  // What dimming makes of a channel at a brightness: the scaled value, but never 0 for a
  // channel that is lit, so a dim word does not go dark.
  auto const expected_dimmed{[](unsigned channel, unsigned brightness) -> uint8_t {
    if (channel == 0u) {
      return 0u;
    }
    uint32_t const scaled{(static_cast<uint32_t>(channel) * brightness) / 256u};
    return (scaled == 0u) ? 1u : static_cast<uint8_t>(scaled);
  }};
  DisplayColor color;
  bool all_match{true};
  for (unsigned channel{0u}; channel <= 255u; ++channel) {
    uint8_t const level{static_cast<uint8_t>(channel)};
    color.SetColor(Pixel(level, level, level));
    for (unsigned brightness{0u}; brightness <= 255u; ++brightness) {
      color.DimmColors(static_cast<uint8_t>(brightness));
      uint8_t const expected{expected_dimmed(channel, brightness)};
      all_match = all_match && (color.GetColorRedDimmed() == expected) &&
                  (color.GetColorGreenDimmed() == expected) &&
                  (color.GetColorBlueDimmed() == expected);
    }
  }
  EXPECT_TRUE(all_match)
      << "dimming must scale every byte pair without overflow and retain the minimum level";
  EXPECT_EQ(color.GetColorRed(), 255u) << "dimming must preserve the configured colour";

  /* The case the loop above walks only on the diagonal: a colour with a channel at 0. */
  color.SetColor(Pixel(255u, 0u, 0u));
  color.DimmColors(0u);
  EXPECT_EQ(color.GetColorRedDimmed(), 1u)
      << "a pure red at the lowest brightness must keep its red at the minimum";
  EXPECT_TRUE((color.GetColorGreenDimmed() == 0u) && (color.GetColorBlueDimmed() == 0u))
      << "and must not gain the green and blue it does not have";
  color.DimmColors(128u);
  EXPECT_TRUE((color.GetColorGreenDimmed() == 0u) && (color.GetColorBlueDimmed() == 0u))
      << "at any brightness";
#endif
}

}  // namespace
