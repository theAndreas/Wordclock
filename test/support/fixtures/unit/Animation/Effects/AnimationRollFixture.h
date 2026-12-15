// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Animation/Effects/AnimationRollTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONROLLFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONROLLFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>
#include <cstddef>

#include "Animations.h"
#include "test/support/clock_face.h"
#include "test/support/display_grid.h"

// The model of a roll's frames, and a word change rolled and checked against it.
class AnimationRollTest : public testing::Test {
 protected:
  enum class RollType : uint8_t { kRight, kLeft, kDown, kUp, kNumberOfRolls };
  static constexpr uint8_t kNumberOfRolls{static_cast<uint8_t>(RollType::kNumberOfRolls)};

  // A word change: the time shown before it and the one shown after.
  struct WordChangeType {
    GridType previous;
    GridType next;
  };

  // A frame of a roll: which way it goes, and how many steps it is in.
  struct RollStepType {
    RollType roll;
    int steps;
  };

  // One frame per task, the last of them the one that finishes: a roll of n steps takes n + 1
  // tasks. The bound is a runaway's, not a measurement.
  using FramesType = std::array<GridType, kColumns + 2u>;

  /*
   * What the display shows after `steps` steps of a roll in `roll`: the previous time moved on
   * by that many rows or columns, and the edge it left filled with as much of the new time as
   * has come in, the part of it that ends up furthest from that edge first.
   */
  static bool RolledPixel(WordChangeType const& change, RollStepType step, int row, int column) {
    GridType const& previous{change.previous};
    GridType const& next{change.next};
    int const steps{step.steps};

    switch (step.roll) {
      case RollType::kRight:
        return (column < steps) ? At(next, row, kColumns - steps + column)
                                : At(previous, row, column - steps);
      case RollType::kLeft:
        return (column >= (kColumns - steps)) ? At(next, row, column - (kColumns - steps))
                                              : At(previous, row, column + steps);
      case RollType::kDown:
        return (row < steps) ? At(next, kRows - steps + row, column)
                             : At(previous, row - steps, column);
      default:
        return (row >= (kRows - steps)) ? At(next, row - (kRows - steps), column)
                                        : At(previous, row + steps, column);
    }
  }

  static GridType Rolled(WordChangeType const& change, RollStepType step) {
    GridType rolled{};

    for (int row{0}; row < kRows; row++) {
      for (int column{0}; column < kColumns; column++) {
        At(rolled, row, column) = RolledPixel(change, step, row, column);
      }
    }
    return rolled;
  }

  static int NumberOfSteps(RollType roll) {
    return ((roll == RollType::kRight) || (roll == RollType::kLeft)) ? kColumns : kRows;
  }

  // Runs the started animation to its end and returns how many frames it showed.
  static std::size_t RecordFrames(Animations& animations, FramesType& frames) {
    std::size_t number_of_frames{0u};
    while ((animations.GetState() == Animations::StateType::kPending) &&
           (number_of_frames < frames.size())) {
      animations.Task(true);
      frames[number_of_frames++] = ReadGrid();
    }
    return number_of_frames;
  }

  // Whether the frames are, step by step, those of a roll in `roll` through the word change.
  static bool ShowsRoll(FramesType const& frames, std::size_t number_of_frames,
                        WordChangeType const& change, RollType roll) {
    if (number_of_frames != (static_cast<std::size_t>(NumberOfSteps(roll)) + 1u)) {
      return false;
    }
    for (int step{1}; step <= NumberOfSteps(roll); step++) {
      if (frames[ToIndex(step - 1)] != Rolled(change, RollStepType{roll, step})) {
        return false;
      }
    }
    return true;
  }

#if ANIMATIONS_SUPPORT_ROLL
  /*
   * Draws the word change to hour:minute, rolls it and checks every frame; marks in `seen` the way
   * it rolled.
   */
  static void CheckRollOfWordChange(Animations& animations, uint8_t hour, uint8_t minute,
                                    std::array<bool, kNumberOfRolls>& seen) {
    DrawClockFace(hour, minute);
    GridType const next{ReadGrid()};
    DrawClockFace(hour, static_cast<uint8_t>((minute + 55u) % 60u));
    WordChangeType const change{ReadGrid(), next};

    animations.SetAnimation(Animations::AnimationIdType::kRoll);
    EXPECT_TRUE(animations.SetTime(hour, minute).IsOk()) << "the roll must start on a word change";

    FramesType frames{};
    std::size_t const number_of_frames{RecordFrames(animations, frames)};

    bool any{false};
    for (uint8_t roll{0u}; roll < kNumberOfRolls; roll++) {
      if (ShowsRoll(frames, number_of_frames, change, static_cast<RollType>(roll))) {
        any = true;
        seen[roll] = true;
      }
    }
    EXPECT_TRUE(any)
        << "every frame of a roll must be the previous time rolled on and the new one rolled in";
    EXPECT_EQ(ReadGrid(), next) << "and the roll must end on the new time";
  }
#endif
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_ANIMATION_EFFECTS_ANIMATIONROLLFIXTURE_H_
