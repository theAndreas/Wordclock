// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The wheel, what it leaves alone, and what the supply is told about it.

#include "ColorCycle.h"

#include <gtest/gtest.h>

#include "Clock.h"
#include "Display.h"
#include "Display/display_current_limit.h"
#include "Pixels.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/ColorCycle/ColorCycleFixture.h"
#include "test/support/printers.h"

namespace {
/*!
 * Test that the cycle changes what the strip carries and leaves the chosen colour alone: the whole
 * point of the cycle being a level of its own. What it paints is on the strip, and what somebody
 * chose is still what the clock answers and what Persistence would store.
 *
 * - Switched on: another colour on the strip, the setting unchanged.
 * - A step of the wheel: another colour again, the setting still unchanged.
 * - Switched off: the chosen colour back, and no cycle level left over the top.
 */
TEST_F(ColorCycleTest, LeavesTheChosenColourAlone) {
  Display& display{Display::GetInstance()};
  ColorCycle& color_cycle{ColorCycle::GetInstance()};

  // Deliberately not on the wheel: full saturation is what the cycle paints, so a colour
  // with three unequal channels cannot be one of its.
  display.SetColor(200u, 120u, 60u);
  Pixel const chosen{FirstLitPixel()};

  color_cycle.SetIsActive(true);
  Pixel const first_of_the_wheel{FirstLitPixel()};
  EXPECT_FALSE(ArePixelsSame(chosen, first_of_the_wheel))
      << "switching the cycle on must change what the strip carries";
  EXPECT_TRUE((display.GetColorRed() == 200u) && (display.GetColorGreen() == 120u) &&
              (display.GetColorBlue() == 60u))
      << "and must not touch the colour that was chosen";

  // A step of the wheel, which is one task run - and a visible one, since what is being
  // checked is that the strip follows it.
  color_cycle.Task();
  EXPECT_FALSE(ArePixelsSame(first_of_the_wheel, FirstLitPixel()))
      << "a step of the wheel must reach the strip";
  EXPECT_EQ(display.GetColorRed(), 200u) << "and still must not touch the setting";

  color_cycle.SetIsActive(false);
  EXPECT_TRUE(ArePixelsSame(chosen, FirstLitPixel()))
      << "switching it off must put the chosen colour back";
  // Nothing was remembered to put back: the setting was never overwritten, which is what
  // makes this work rather than a saved copy somewhere.
  EXPECT_FALSE(display.IsColorCycleActive()) << "with no cycle level left over the top";
}

/*!
 * Test that the wheel is a full round of saturated colours: in 256 steps every colour has a channel
 * at full and one at zero, the round passes all three primaries, and it closes. Checked through the
 * module rather than against the conversion, because the property is what reaches the strip.
 */
TEST_F(ColorCycleTest, WalksTheWholeWheel) {
  Display const& display{Display::GetInstance()};
  ColorCycle& color_cycle{ColorCycle::GetInstance()};

  color_cycle.SetIsActive(true);

  Pixel const start{display.GetColorCycle()};
  bool red_led{false};
  bool green_led{false};
  bool blue_led{false};
  bool every_one_saturated{true};
  bool none_washed_out{true};

  /* 256 steps, which is the round: the hue is a byte and closes by overflowing. */
  for (uint16_t step{0u}; step < 256u; step++) {
    Pixel const shown{display.GetColorCycle()};
    uint8_t const red{shown.GetRed()};
    uint8_t const green{shown.GetGreen()};
    uint8_t const blue{shown.GetBlue()};

    every_one_saturated = every_one_saturated && HasChannelAtFull(shown);
    none_washed_out = none_washed_out && HasChannelDark(shown);
    red_led = red_led || Leads(red, green, blue);
    green_led = green_led || Leads(green, red, blue);
    blue_led = blue_led || Leads(blue, red, green);

    color_cycle.Task();
  }

  EXPECT_TRUE(every_one_saturated) << "every colour of the round must have a channel at full";
  EXPECT_TRUE(none_washed_out) << "and one at zero, or it is a pale white rather than a hue";
  EXPECT_TRUE(red_led && green_led && blue_led)
      << "the round must pass through all three primaries";
  EXPECT_TRUE(ArePixelsSame(start, display.GetColorCycle())) << "and 256 steps must close it";
}

/*!
 * Test that a cycle switched off keeps its hue, so that switched on again it carries on from there,
 * and paints nothing over the chosen colour.
 */
TEST_F(ColorCycleTest, StandsStillWhenSwitchedOff) {
  ColorCycle& color_cycle{ColorCycle::GetInstance()};
  uint8_t const hue_before{color_cycle.GetHue()};

  color_cycle.Task();
  color_cycle.Task();
  EXPECT_EQ(color_cycle.GetHue(), hue_before) << "a cycle that is off must not step the wheel";
  EXPECT_FALSE(Display::GetInstance().IsColorCycleActive()) << "nor paint over the chosen colour";
}

/*!
 * Test that the cycle stands still on a dark display, which is not a display to cycle, and carries
 * on where it left off once the display is back. What this protects is not the arithmetic but the
 * supply switch: it waits for a pixel buffer that has settled, and a wheel stepping through the
 * night would hold that wait open for as long as the night lasts.
 */
TEST_F(ColorCycleTest, StandsStillOnADarkDisplay) {
  Display& display{Display::GetInstance()};
  ColorCycle& color_cycle{ColorCycle::GetInstance()};

  color_cycle.SetIsActive(true);
  color_cycle.Task();

  uint8_t const hue_when_lit{color_cycle.GetHue()};

  display.Disable();
  color_cycle.Task();
  color_cycle.Task();
  EXPECT_EQ(color_cycle.GetHue(), hue_when_lit) << "a display that is off must not step the wheel";

  display.Enable();
  color_cycle.Task();
  EXPECT_NE(color_cycle.GetHue(), hue_when_lit)
      << "and it must carry on where it left off once it is back";
}

/*!
 * Test that the supply cap follows the colour the cycle shows, not the colour in the setting: the
 * one place where getting this wrong is not cosmetic. The cap is computed from a colour, and with
 * the cycle running the colour on the strip is not the colour in the setting - so a cap taken from
 * the setting would let a saturated hue draw against the budget of whatever pale value happens to
 * be stored underneath it.
 *
 * - A tenth of one channel set, every pixel lit: uncapped.
 * - The cycle stepped to two channels near full: capped by that colour.
 * - The cycle stopped: uncapped again.
 */
TEST_F(ColorCycleTest, BudgetsTheColourItShows) {
  Display& display{Display::GetInstance()};
  ColorCycle& color_cycle{ColorCycle::GetInstance()};

  /*
   * A tenth of one channel: the cheapest colour there is, and one this display draws so
   * little of that the cap lifts entirely. Every pixel lit, so the count is not what makes
   * the difference below.
   */
  display.SetColor(25u, 0u, 0u);
  display.Test();
  EXPECT_EQ(GetMaster(), display_current_limit::kNoLimit)
      << "a tenth of one channel must run uncapped";

  /*
   * Stepped to a corner of the wheel rather than to a chosen hue: two channels near full is
   * where a saturated colour costs enough for the cap to bite, and which hue that is follows
   * from the conversion rather than from a number written down here.
   */
  color_cycle.SetIsActive(true);
  for (uint16_t step{0u}; step < 256u; step++) {
    Pixel const shown{display.GetColorCycle()};

    if (display_current_limit::ToChannelSum(shown.GetRed(), shown.GetGreen(), shown.GetBlue()) >=
        500u) {
      break;
    }
    color_cycle.Task();
  }

  Pixel const shown{display.GetColorCycle()};
  uint16_t const shown_sum{
      display_current_limit::ToChannelSum(shown.GetRed(), shown.GetGreen(), shown.GetBlue())};
  uint8_t const shown_limit{display_current_limit::ToBrightnessLimit(
      PIXELS_NUMBER_OF_LEDS, PIXELS_NUMBER_OF_LEDS, shown_sum)};

  EXPECT_GE(shown_sum, 500u) << "the wheel must reach a colour with two channels near full";
  EXPECT_LT(shown_limit, display_current_limit::kNoLimit)
      << "which on a full display is more than the budget allows";
  EXPECT_EQ(GetMaster(), shown_limit) << "so the cap must follow the colour the cycle is showing";
  // The failure this guards: budgeting the stored colour would leave the strip uncapped
  // while it draws twenty times what that colour would.
  EXPECT_NE(GetMaster(), display_current_limit::kNoLimit)
      << "rather than the tenth of a channel that is merely set";

  color_cycle.SetIsActive(false);
  EXPECT_EQ(GetMaster(), display_current_limit::kNoLimit) << "and lift again when the cycle stops";
}

}  // namespace
