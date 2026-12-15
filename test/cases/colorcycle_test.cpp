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
#include "test/support/printers.h"

namespace {
/*
 * The colour the strip is actually carrying, read off the first lit pixel. The buffer holds
 * the colour already dimmed by the brightness, so the cases below set a brightness that
 * leaves the channels recognisable rather than comparing against exact values.
 */
Pixel FirstLitPixel() {
  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    Pixel const candidate{Pixels::GetInstance().GetPixel(index)};

    if ((candidate.GetRed() != 0u) || (candidate.GetGreen() != 0u) || (candidate.GetBlue() != 0u)) {
      return candidate;
    }
  }
  return Pixel(0u, 0u, 0u);
}

// One channel at full is the outside edge of the wheel, one channel dark is what keeps it from
// being a paler white - together they are "saturated".
bool HasChannelAtFull(Pixel pixel) {
  return (pixel.GetRed() == 255u) || (pixel.GetGreen() == 255u) || (pixel.GetBlue() == 255u);
}
bool HasChannelDark(Pixel pixel) {
  return (pixel.GetRed() == 0u) || (pixel.GetGreen() == 0u) || (pixel.GetBlue() == 0u);
}

// Whether `channel` is the strongest of the three.
bool Leads(uint8_t channel, uint8_t other, uint8_t another) {
  return (channel > other) && (channel > another);
}

bool ArePixelsSame(Pixel left, Pixel right) {
  return (left.GetRed() == right.GetRed()) && (left.GetGreen() == right.GetGreen()) &&
         (left.GetBlue() == right.GetBlue());
}

uint8_t GetMaster() { return Pixels::GetInstance().GetBrightness(); }

/*
 * A lit clock face at full brightness, the cycle off, and a colour that is nobody's hue on
 * the wheel - so a pixel carrying the wheel's colour cannot be mistaken for one carrying the
 * setting.
 */
void StartFromWhiteClockFace() {
  Display& display{Display::GetInstance()};

  ColorCycle::GetInstance().SetIsActive(false);
  display.Enable();
  display.SetBrightness(255u);
  display.SetColor(255u, 255u, 255u);
  EXPECT_TRUE(Clock::GetInstance().SetTime(10u, 5u).IsOk()) << "test clock time must be accepted";
  EXPECT_TRUE(display.Show().IsOk()) << "the clock face must reach the strip";
}

}  // namespace

// The whole point of the cycle being a level of its own: what it paints is on the strip, and
// what somebody chose is still what the clock answers and what Persistence would store.
TEST(ColorCycleTest, LeavesTheChosenColourAlone) {
  Display& display{Display::GetInstance()};
  ColorCycle& color_cycle{ColorCycle::GetInstance()};

  StartFromWhiteClockFace();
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

  StartFromWhiteClockFace();
}

// What the wheel is: a full round of saturated colours. Checked through the module rather
// than against the conversion, because the property is what reaches the strip.
TEST(ColorCycleTest, WalksTheWholeWheel) {
  Display const& display{Display::GetInstance()};
  ColorCycle& color_cycle{ColorCycle::GetInstance()};

  StartFromWhiteClockFace();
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

  color_cycle.SetIsActive(false);
  StartFromWhiteClockFace();
}

/*
 * A dark display is not a display to cycle. What this protects is not the arithmetic but the
 * supply switch: it waits for a pixel buffer that has settled, and a wheel stepping through
 * the night would hold that wait open for as long as the night lasts.
 */
TEST(ColorCycleTest, StandsStillOnADarkDisplay) {
  Display& display{Display::GetInstance()};
  ColorCycle& color_cycle{ColorCycle::GetInstance()};

  StartFromWhiteClockFace();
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

  color_cycle.SetIsActive(false);
  StartFromWhiteClockFace();
}

/*
 * The one place where getting this wrong is not cosmetic. The supply cap is computed from a
 * colour, and with the cycle running the colour on the strip is not the colour in the
 * setting - so a cap taken from the setting would let a saturated hue draw against the
 * budget of whatever pale value happens to be stored underneath it.
 */
TEST(ColorCycleTest, BudgetsTheColourItShows) {
  Display& display{Display::GetInstance()};
  ColorCycle& color_cycle{ColorCycle::GetInstance()};

  StartFromWhiteClockFace();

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

  StartFromWhiteClockFace();
}
