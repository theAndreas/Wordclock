// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The curve that turns a brightness setting into the light it gives.

#include "GammaCorrection/gamma_correction.h"

#include <gtest/gtest.h>

#include "test/support/printers.h"

namespace {

/*!
 * Test that the curve rises from off to full one doubling at a time, checked at its ends, by its
 * shape and at a value from each end of the shift range. The middle ones are what the construction
 * gives directly: one stored value, shifted once per doubling below the top.
 *
 * - The settings 0, 1 and 255: unchanged.
 * - Every step: never falling.
 * - The settings 31 and 32, 128 and 254: where the first doubling ends and the second begins, half,
 *   and the top of the stored doubling unshifted.
 */
TEST(GammaCorrectionTest, RisesFromOffToFullOneDoublingAtATime) {
  EXPECT_EQ(gamma_correction::Correct(0u), 0u)
      << "a setting of 0 must stay 0, not the faintest light";
  EXPECT_EQ(gamma_correction::Correct(1u), 1u)
      << "the first step above 0 must be the faintest light there is";
  EXPECT_EQ(gamma_correction::Correct(255u), 255u) << "the full setting must stay full";

  bool rising{true};
  for (unsigned value{1u}; value <= 255u; ++value) {
    rising = rising && (gamma_correction::Correct(static_cast<uint8_t>(value - 1u)) <=
                        gamma_correction::Correct(static_cast<uint8_t>(value)));
  }
  EXPECT_TRUE(rising)
      << "the curve must never fall, not even where one doubling hands over to the next";

  EXPECT_TRUE((gamma_correction::Correct(31u) == 1u) && (gamma_correction::Correct(32u) == 2u))
      << "the first doubling must end at setting 31 and the second begin at 32";
  EXPECT_EQ(gamma_correction::Correct(128u), 16u)
      << "half the setting must be 133 shifted down three doublings";
  EXPECT_EQ(gamma_correction::Correct(254u), 255u)
      << "the last step must be the top of the stored doubling, unshifted";
}

}  // namespace
