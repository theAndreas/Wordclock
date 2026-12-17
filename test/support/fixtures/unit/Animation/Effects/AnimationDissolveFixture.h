// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/Effects/AnimationDissolveTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONDISSOLVEFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONDISSOLVEFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <cstddef>
#include <vector>

#include "Animation.h"
#include "AnimationDissolve.h"
#include "Pixels.h"
#include "test/support/clock_face.h"

// The pixels a dissolve turns, read off the display step by step.
class AnimationDissolveTest : public testing::Test {
 protected:
  // The minutes between the clock face a dissolve starts from and its new time: a word change.
  static constexpr uint8_t kMinutesBefore{5u};
  // The steps a dissolve may take at most before a case gives up on it: one per pixel and one to
  // end it.
  static constexpr std::size_t kMostSteps{static_cast<std::size_t>(PIXELS_NUMBER_OF_PIXELS) + 1u};

  // Whether the pixel at `index` is lit in `pixels`.
  static bool IsLit(PixelBufferType const& pixels, uint8_t index) {
    return (pixels[index].GetRed() != 0u) || (pixels[index].GetGreen() != 0u) ||
           (pixels[index].GetBlue() != 0u);
  }

  // The indices of the pixels lit in one of `left` and `right` and not in the other.
  static std::vector<uint8_t> DifferingPixels(PixelBufferType const& left,
                                              PixelBufferType const& right) {
    std::vector<uint8_t> indices;

    for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
      if (IsLit(left, index) != IsLit(right, index)) {
        indices.push_back(index);
      }
    }
    return indices;
  }

  /*
   * Dissolves from the clock face kMinutesBefore before `hour`:`minute` to `hour`:`minute`,
   * through the animation itself, and returns the pixel each step changed, in the order of the
   * steps; a step that changed no pixel or more than one fails the case. The step that ends it is
   * not counted.
   */
  static std::vector<uint8_t> DissolveOrder(uint8_t hour, uint8_t minute) {
    AnimationDissolve dissolve;
    dissolve.Init();
    (void)DrawClockFace(hour, static_cast<uint8_t>(minute - kMinutesBefore));

    EXPECT_TRUE(dissolve.SetTime(hour, minute).IsOk()) << "a valid time must start it";
    std::vector<uint8_t> order;
    PixelBufferType before{ReadPixels()};
    while ((dissolve.GetState() != Animation::StateType::kIdle) && (order.size() < kMostSteps)) {
      dissolve.Task();
      PixelBufferType const after{ReadPixels()};
      if (dissolve.GetState() != Animation::StateType::kIdle) {
        std::vector<uint8_t> const changed{DifferingPixels(before, after)};
        EXPECT_EQ(changed.size(), 1u) << "step " << order.size() << " must change one pixel";
        if (!changed.empty()) {
          order.push_back(changed.front());
        }
      }
      before = after;
    }
    return order;
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONDISSOLVEFIXTURE_H_
