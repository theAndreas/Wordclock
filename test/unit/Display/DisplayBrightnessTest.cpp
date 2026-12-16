// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * What the light sensor's reading does to the display's brightness.
 *
 * The automatic is checked on DisplayBrightness itself rather than through the strip: what is at
 * stake is the mapping from lux to a level, and the strip only shows whether a pixel ended up lit
 * at all.
 *
 * None of this was covered before, and both tests below fail on the arithmetic that stood here: the
 * lower calibration bound was read nowhere, and the upper one defaulted to the sensor's 65535 lx,
 * which left every indoor clock pinned to the automatic's floor.
 */

#include "DisplayBrightness.h"

#include <gtest/gtest.h>

#include "Illuminance.h"
#include "test/support/fixtures/unit/Display/DisplayBrightnessFixture.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that the defaults, the state every clock is in until somebody calibrates one, take a living
 * room to a level somebody would call dimmed rather than to the floor. That floor is what the
 * previous scale gave for anything short of direct sunlight, and a display stuck at 8 of 255 reads
 * as a broken sensor, not as a default.
 *
 * - A dark room, a living room, a bright room and the calibrated maximum: rising from the floor to
 *   the setting, the living room clearly off the floor.
 * - Above the sensor's upper bound: the setting still.
 * - Bounds at the sensor's full range, the old default: the living room back on the floor.
 */
TEST_F(DisplayBrightnessTest, DimsALivingRoomOffTheFloorByDefault) {
  uint8_t const dark{AutomaticAt(0u, 255u)};
  uint8_t const living_room{AutomaticAt(100u, 255u)};
  uint8_t const bright_room{AutomaticAt(500u, 255u)};
  uint8_t const daylight_brightness{AutomaticAt(BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE, 255u)};

  EXPECT_EQ(dark, kAutomaticFloor) << "an unlit room takes the display to the floor and no further";
  EXPECT_GT(living_room, (kAutomaticFloor * 2u)) << "a living room has to be clearly off the floor";
  EXPECT_LT(living_room, bright_room) << "and darker than a bright one";
  EXPECT_LT(bright_room, daylight_brightness)
      << "which is darker again than the calibrated maximum";
  EXPECT_EQ(daylight_brightness, 255u)
      << "at that maximum the automatic gives back the brightness that was set";

  /* Above the upper bound there is nothing left to give, and no wrap on the way. */
  EXPECT_EQ(AutomaticAt(BH1750::kIlluminanceMaxLxValue, 255u), 255u)
      << "and it stays there above it";

  /*
   * The scale that used to stand here, kept as a bound rather than as a story: calibrating
   * to the sensor's own ceiling is what the old default was, and it puts the same living
   * room straight back on the floor.
   */
  SetBounds(0u, BH1750::kIlluminanceMaxLxValue);
  EXPECT_EQ(AutomaticAt(100u, 255u), kAutomaticFloor)
      << "the sensor's full range is what pinned a room to the floor";
}

/*!
 * Test that the automatic spreads between both bounds, the lower one too, because it used to be
 * decoration: the procedure that calibrates it answered, Persistence saved it across a restart, and
 * the brightness never moved by a single step.
 *
 * - The floor raised under an unchanged room: the display darker.
 * - At and below the lower bound: the floor; at the upper bound: the full setting.
 * - Bounds in the wrong order, and a span of nothing: the setting left alone.
 * - A setting below the floor: left where it was.
 */
TEST_F(DisplayBrightnessTest, SpreadsTheAutomaticBetweenBothBounds) {
  SetBounds(0u, 1000u);
  uint8_t const over_a_low_floor{AutomaticAt(500u, 255u)};

  SetBounds(400u, 1000u);
  uint8_t const over_a_high_floor{AutomaticAt(500u, 255u)};

  EXPECT_LT(over_a_high_floor, over_a_low_floor)
      << "the calibrated minimum has to change what the display does";

  /* The ends of the span, which is where a spread differs from a division. */
  SetBounds(200u, 800u);
  EXPECT_EQ(AutomaticAt(200u, 255u), kAutomaticFloor)
      << "at the lower bound the display sits on the floor";
  EXPECT_EQ(AutomaticAt(100u, 255u), kAutomaticFloor) << "and below it as well";
  EXPECT_EQ(AutomaticAt(800u, 255u), 255u) << "at the upper bound it is the full setting";

  /*
   * Bounds in the wrong order are what a calibration done the wrong way round stores, and
   * nothing rejects them. The display keeps what its owner set rather than dividing by a
   * span of zero.
   */
  SetBounds(900u, 100u);
  EXPECT_EQ(AutomaticAt(500u, 200u), 200u) << "bounds in the wrong order leave the setting alone";
  SetBounds(500u, 500u);
  EXPECT_EQ(AutomaticAt(500u, 200u), 200u) << "and so does a span of nothing";

  /* A setting already below the floor is the owner's, not the automatic's to raise. */
  SetBounds(1u, 1000u);
  EXPECT_EQ(AutomaticAt(1000u, 4u), 4u) << "a setting under the floor is left where it was";
}

}  // namespace
