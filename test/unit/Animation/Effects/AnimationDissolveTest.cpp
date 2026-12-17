// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// That the dissolve turns the pixels that change one at a time, in an order the time scatters.

#include "AnimationDissolve.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <algorithm>
#include <vector>

#include "Animation.h"
#include "AnimationError.h"
#include "Animations.h"
#include "ClockError.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"

namespace {

// Whether the pixel at `index` is lit in `pixels`.
bool IsLit(PixelBufferType const& pixels, uint8_t index) {
  return (pixels[index].GetRed() != 0u) || (pixels[index].GetGreen() != 0u) ||
         (pixels[index].GetBlue() != 0u);
}

// The indices of the pixels lit in one of `left` and `right` and not in the other.
std::vector<uint8_t> DifferingPixels(PixelBufferType const& left, PixelBufferType const& right) {
  std::vector<uint8_t> indices;

  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    if (IsLit(left, index) != IsLit(right, index)) {
      indices.push_back(index);
    }
  }
  return indices;
}

/*
 * Dissolves from the clock face of `from_hour`:`from_minute` to `to_hour`:`to_minute`, through the
 * animation itself, and returns the pixel each step changed, in the order of the steps; a step
 * that changed no pixel or more than one fails the case. The step that ends it is not counted.
 */
std::vector<uint8_t> DissolveOrder(uint8_t from_hour, uint8_t from_minute, uint8_t to_hour,
                                   uint8_t to_minute) {
  AnimationDissolve dissolve;
  dissolve.Init();
  (void)DrawClockFace(from_hour, from_minute);

  EXPECT_TRUE(dissolve.SetTime(to_hour, to_minute).IsOk()) << "a valid time must start it";
  std::vector<uint8_t> order;
  PixelBufferType before{ReadPixels()};
  while ((dissolve.GetState() != Animation::StateType::kIdle) &&
         (order.size() <= PIXELS_NUMBER_OF_PIXELS)) {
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

/*!
 * Test that the dissolve turns every pixel that changes once, one per step, and ends on the new
 * time.
 *
 * - Each step turns exactly one pixel, from the previous time to the new one.
 * - Every pixel the two times differ in is turned, and no other.
 * - The step after the last ends it, on the new time as the clock draws it.
 */
TEST(AnimationDissolveTest, TurnsEachChangingPixelOnceAndEndsOnTheNewTime) {
  Animations& animations{Animations::GetInstance()};

  StartFromADefaultDisplay();
  // The target first, as drawing a face leaves it on the display, and the dissolve starts from
  // the previous one.
  PixelBufferType const target{DrawClockFace(10u, 40u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};
  std::vector<uint8_t> const changing{DifferingPixels(previous, target)};
  ASSERT_FALSE(changing.empty()) << "the two times must differ";

  std::vector<uint8_t> order{DissolveOrder(10u, 35u, 10u, 40u)};
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "the dissolve must end on the new time";
  std::sort(order.begin(), order.end());
  EXPECT_EQ(order, changing) << "every differing pixel must be turned once, and no other";

  (void)DrawClockFace(10u, 35u);
  animations.SetAnimation(Animations::AnimationIdType::kDissolve);
  animations.SetTime(10u, 40u);
  EXPECT_EQ(RunAnimationToItsEnd(), static_cast<int>(changing.size()) + 1)
      << "through Animations, one step per changing pixel and one to end it";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), target)) << "and end on the new time";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
}

/*!
 * Test that the order is scattered over the display, the same for the same time and another for
 * the same word change at another time of day.
 *
 * - Not the order of the pixels' indices, which a sweep would give.
 * - Twenty to eleven in the morning twice: the same order.
 * - Twenty to eleven in the evening, the same words: another order.
 */
TEST(AnimationDissolveTest, ScattersTheOrderByTheTime) {
  StartFromADefaultDisplay();

  std::vector<uint8_t> const morning{DissolveOrder(10u, 35u, 10u, 40u)};
  ASSERT_GT(morning.size(), 2u) << "the change must turn more than two pixels";
  EXPECT_FALSE(std::is_sorted(morning.begin(), morning.end()))
      << "the pixels must not turn in the order of their indices";
  EXPECT_EQ(DissolveOrder(10u, 35u, 10u, 40u), morning) << "the same time must turn the same";

  std::vector<uint8_t> const evening{DissolveOrder(22u, 35u, 22u, 40u)};
  std::vector<uint8_t> sorted_morning{morning};
  std::vector<uint8_t> sorted_evening{evening};
  std::sort(sorted_morning.begin(), sorted_morning.end());
  std::sort(sorted_evening.begin(), sorted_evening.end());
  ASSERT_EQ(sorted_evening, sorted_morning) << "the evening must change the same pixels";
  EXPECT_NE(evening, morning) << "another time of day must turn them in another order";
}

/*!
 * Test that the dissolve refuses a time it cannot show, ends on the first step with nothing to
 * change, and ends on a time it is given while it runs. Animations does not pass a time on to a
 * running animation, so the case drives the dissolve itself.
 *
 * - A step while idle: nothing drawn.
 * - An invalid time: kInvalidTime, and the dissolve stays idle.
 * - The time on the display: the first step ends it, with the display as it was.
 * - A newer time while it runs: kBusy, and it ends on the newer time all the same.
 */
TEST(AnimationDissolveTest, RefusesAnInvalidTimeAndEndsOnTheNewest) {
  AnimationDissolve dissolve;
  dissolve.Init();

  StartFromADefaultDisplay();
  PixelBufferType const newest{DrawClockFace(10u, 45u)};
  PixelBufferType const previous{DrawClockFace(10u, 35u)};

  dissolve.Task();
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), previous)) << "an idle dissolve must draw nothing";

  EXPECT_EQ(dissolve.SetTime(24u, 0u), ClockError::kInvalidTime) << "hour 24 must be refused";
  EXPECT_EQ(dissolve.GetState(), Animation::StateType::kIdle) << "and the dissolve must stay idle";

  EXPECT_TRUE(dissolve.SetTime(10u, 35u).IsOk()) << "the time on the display must start it";
  dissolve.Task();
  EXPECT_EQ(dissolve.GetState(), Animation::StateType::kIdle)
      << "with nothing to change, the first step must end it";
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), previous)) << "and leave the time as it was";

  EXPECT_TRUE(dissolve.SetTime(10u, 40u).IsOk()) << "a valid time must start the dissolve";
  dissolve.Task();
  EXPECT_EQ(dissolve.SetTime(10u, 45u), AnimationError::kBusy)
      << "a time given while it runs must be answered as busy";

  int steps{0};
  while ((dissolve.GetState() != Animation::StateType::kIdle) &&
         (steps < static_cast<int>(PIXELS_NUMBER_OF_PIXELS))) {
    dissolve.Task();
    steps++;
  }
  EXPECT_TRUE(ArePixelsEqual(ReadPixels(), newest)) << "the dissolve must end on the newest time";
}

}  // namespace
