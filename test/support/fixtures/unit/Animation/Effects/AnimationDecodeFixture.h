// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/Effects/AnimationDecodeTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONDECODEFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONDECODEFIXTURE_H_

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "test/support/picture.h"

// The pixels of a row over the steps of a run, among which others flicker.
class AnimationDecodeTest : public testing::Test {
 protected:
  // How many of the last of `rows` in turn light every pixel that `letters` lights, whatever
  // other pixels they light.
  static std::ptrdiff_t CountLastShowing(PictureType const& rows, std::string const& letters) {
    auto const shows{[&letters](std::string const& row) {
      return std::equal(letters.begin(), letters.end(), row.begin(),
                        [](char letter, char pixel) { return (letter != '#') || (pixel == '#'); });
    }};
    return std::find_if_not(rows.rbegin(), rows.rend(), shows) - rows.rbegin();
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONDECODEFIXTURE_H_
