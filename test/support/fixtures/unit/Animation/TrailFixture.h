// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/TrailTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_TRAILFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_TRAILFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include "Display.h"

// A trail along the plainest path there is.
class TrailTest : public testing::Test {
 protected:
  // The length of the trail the cases run, in pixels.
  static constexpr uint8_t kLength{3u};

  // The path that takes the pixels in the order of their indices.
  static Display::IndexType InIndexOrder(uint8_t position) { return position; }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_TRAILFIXTURE_H_
