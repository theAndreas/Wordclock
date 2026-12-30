// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/Effects/AnimationRadarTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONRADARFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONRADARFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numeric>
#include <vector>

#include "Animation.h"
#include "AnimationRadar.h"
#include "Display.h"
#include "Pixels.h"
#include "test/support/clock_face.h"

// A run of the radar read as what each of its steps shows, a pixel at a time.
class AnimationRadarTest : public testing::Test {
 protected:
  // The steps that draw: 64 directions, and the beam of 4 and the trail of 16 behind the last.
  static constexpr int kDrawingSteps{84};

  using LevelsType = std::vector<int>;

  // What the display shows after each drawing step of a run to `hour`:`minute`, from what it
  // shows now.
  static std::vector<PixelBufferType> RunTo(uint8_t hour, uint8_t minute) {
    AnimationRadar radar;
    radar.Init();
    EXPECT_TRUE(radar.SetTime(hour, minute).IsOk()) << "a valid time must start the radar";

    std::vector<PixelBufferType> steps{};
    for (int step{0}; step < kDrawingSteps; step++) {
      radar.Task();
      steps.push_back(ReadPixels());
    }
    return steps;
  }

  // Steps the radar through what is left of a run, which must end it.
  static void RunToTheEnd(AnimationRadar& radar) {
    for (int step{0}; step <= kDrawingSteps; step++) {
      radar.Task();
    }
    EXPECT_EQ(radar.GetState(), Animation::StateType::kIdle) << "the radar must come to its end";
  }

  // The steps that first light each pixel in a run that started on a dark display, the pixels in
  // the order of their angle, clockwise from the top.
  static std::vector<int> ArrivalsClockwise(std::vector<PixelBufferType> const& steps) {
    std::vector<int> arrivals{};
    for (uint8_t const index : PixelsClockwise()) {
      LevelsType const levels{LevelsOf(steps, index)};
      auto const first{
          std::find_if(levels.begin(), levels.end(), [](int level) { return level > 0; })};
      arrivals.push_back(static_cast<int>(first - levels.begin()));
    }
    return arrivals;
  }

  // How bright the pixel at `index` is after each step, as the sum of its channels.
  static LevelsType LevelsOf(std::vector<PixelBufferType> const& steps, uint8_t index) {
    LevelsType levels{};
    for (PixelBufferType const& pixels : steps) {
      levels.push_back(Level(pixels, index));
    }
    return levels;
  }

  static int Level(PixelBufferType const& pixels, uint8_t index) {
    return pixels[index].GetRed() + pixels[index].GetGreen() + pixels[index].GetBlue();
  }

  // The levels of the steps from `from` up to, but without, `to`.
  static LevelsType Between(LevelsType const& levels, int from, int to) {
    return LevelsType{levels.begin() + from, levels.begin() + to};
  }

  // Whether each level is below the one before it, and the last one still above 0.
  static bool IsFadingButLit(LevelsType const& levels) {
    bool const is_falling{std::adjacent_find(levels.begin(), levels.end(), std::less_equal<>{}) ==
                          levels.end()};
    return is_falling && (levels.back() > 0);
  }

 private:
  // The angle of a pixel as seen from the centre, clockwise from the top, in radians from 0 on.
  static double ClockwiseAngle(uint8_t index) {
    double const right{Display::IndexToColumn(index) - ((DISPLAY_NUMBER_OF_COLUMNS - 1) / 2.0)};
    double const down{Display::IndexToRow(index) - ((DISPLAY_NUMBER_OF_ROWS - 1) / 2.0)};
    double const angle{std::atan2(right, -down)};
    return (angle < 0.0) ? (angle + (2.0 * std::acos(-1.0))) : angle;
  }

  static std::vector<uint8_t> PixelsClockwise() {
    std::vector<uint8_t> indices(static_cast<std::size_t>(PIXELS_NUMBER_OF_PIXELS));
    std::iota(indices.begin(), indices.end(), uint8_t{0u});
    std::sort(indices.begin(), indices.end(), [](uint8_t left, uint8_t right) {
      return ClockwiseAngle(left) < ClockwiseAngle(right);
    });
    return indices;
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONRADARFIXTURE_H_
