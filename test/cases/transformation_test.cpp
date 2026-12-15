// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The shifts of the display, and the roll animation that is their one user in every direction.

#include "Transformation/transformation.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>

#include "Animations.h"
#include "Clock.h"
#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"
#include "utl/index_error.h"

namespace {
using GridType = std::array<std::array<bool, DISPLAY_NUMBER_OF_COLUMNS>, DISPLAY_NUMBER_OF_ROWS>;

constexpr uint8_t kRows{DISPLAY_NUMBER_OF_ROWS};
constexpr uint8_t kColumns{DISPLAY_NUMBER_OF_COLUMNS};

// The models below count in int, because a step can be negative; an index they reach is not.
std::size_t ToIndex(int value) { return static_cast<std::size_t>(value); }
bool& At(GridType& grid, int row, int column) { return grid[ToIndex(row)][ToIndex(column)]; }
bool At(GridType const& grid, int row, int column) { return grid[ToIndex(row)][ToIndex(column)]; }

// Whether each pixel is lit, which is all a shift moves: a pixel is written in the colour the
// display writes now, so its colour says nothing about where it came from.
GridType ReadGrid() {
  GridType grid{};

  for (uint8_t row{0u}; row < kRows; row++) {
    for (uint8_t column{0u}; column < kColumns; column++) {
      grid[row][column] = Display::GetInstance().GetPixel(column, row);
    }
  }
  return grid;
}

void WriteGrid(GridType const& grid) {
  Display& display{Display::GetInstance()};

  display.Clear();
  for (uint8_t row{0u}; row < kRows; row++) {
    for (uint8_t column{0u}; column < kColumns; column++) {
      if (grid[row][column]) {
        display.SetPixel(column, row);
      }
    }
  }
}

/*
 * A picture no shift maps onto itself: the four corners, a pixel off each edge's centre, and
 * the diagonal of a corner. Rotation shows in the corners, a lost row or column in the edges.
 */
GridType Pattern() {
  GridType grid{};

  grid[0][0] = true;
  grid[0][kColumns - 1u] = true;
  grid[kRows - 1u][0] = true;
  grid[kRows - 1u][kColumns - 1u] = true;
  grid[0][3] = true;
  grid[4][0] = true;
  grid[kRows - 1u][6] = true;
  grid[2][kColumns - 1u] = true;
  for (uint8_t step{1u}; step < 4u; step++) {
    grid[step][step] = true;
  }
  return grid;
}

// The model each shift is checked against: a pixel taken from `step` rows and columns away,
// and from the opposite edge when rotating, or dark when not.
// The rows' step before the columns', as the grid is indexed; its two callers pass one as 0.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
GridType Shifted(GridType const& grid, int row_step, int column_step, bool rotate) {
  GridType shifted{};

  for (int row{0}; row < kRows; row++) {
    for (int column{0}; column < kColumns; column++) {
      int from_row{row - row_step};
      int from_column{column - column_step};
      bool const inside{(from_row >= 0) && (from_row < kRows) && (from_column >= 0) &&
                        (from_column < kColumns)};

      if (!inside && !rotate) {
        continue;
      }
      from_row = (from_row + kRows) % kRows;
      from_column = (from_column + kColumns) % kColumns;
      At(shifted, row, column) = At(grid, from_row, from_column);
    }
  }
  return shifted;
}

// The same, for one row only; the rest of the grid stays where it was.
GridType ShiftedRow(GridType const& grid, int row, int column_step, bool rotate) {
  GridType const whole{Shifted(grid, 0, column_step, rotate)};
  GridType shifted{grid};

  shifted[ToIndex(row)] = whole[ToIndex(row)];
  return shifted;
}

// And for one column only.
GridType ShiftedColumn(GridType const& grid, int column, int row_step, bool rotate) {
  GridType const whole{Shifted(grid, row_step, 0, rotate)};
  GridType shifted{grid};

  for (uint8_t line{0u}; line < kRows; line++) {
    At(shifted, line, column) = At(whole, line, column);
  }
  return shifted;
}

enum class RollType : uint8_t { kRight, kLeft, kDown, kUp, kNumberOfRolls };
constexpr uint8_t kNumberOfRolls{static_cast<uint8_t>(RollType::kNumberOfRolls)};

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

/*
 * What the display shows after `steps` steps of a roll in `roll`: the previous time moved on
 * by that many rows or columns, and the edge it left filled with as much of the new time as
 * has come in, the part of it that ends up furthest from that edge first.
 */
bool RolledPixel(WordChangeType const& change, RollStepType step, int row, int column) {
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

GridType Rolled(WordChangeType const& change, RollStepType step) {
  GridType rolled{};

  for (int row{0}; row < kRows; row++) {
    for (int column{0}; column < kColumns; column++) {
      At(rolled, row, column) = RolledPixel(change, step, row, column);
    }
  }
  return rolled;
}

int NumberOfSteps(RollType roll) {
  return ((roll == RollType::kRight) || (roll == RollType::kLeft)) ? kColumns : kRows;
}
}  // namespace

TEST(TransformationTest, ShiftsMoveEveryPixelByOne) {
  GridType const pattern{Pattern()};

  for (bool const rotate : {false, true}) {
    WriteGrid(pattern);
    transformation::ShiftRight(rotate);
    EXPECT_EQ(ReadGrid(), Shifted(pattern, 0, 1, rotate))
        << "a shift to the right must move every pixel one column";
    WriteGrid(pattern);
    transformation::ShiftLeft(rotate);
    EXPECT_EQ(ReadGrid(), Shifted(pattern, 0, -1, rotate))
        << "a shift to the left must move every pixel one column";
    WriteGrid(pattern);
    transformation::ShiftDown(rotate);
    EXPECT_EQ(ReadGrid(), Shifted(pattern, 1, 0, rotate))
        << "a shift down must move every pixel one row";
    WriteGrid(pattern);
    transformation::ShiftUp(rotate);
    EXPECT_EQ(ReadGrid(), Shifted(pattern, -1, 0, rotate))
        << "a shift up must move every pixel one row";

    // The first and the last line, where the edge is, and one in between.
    for (uint8_t const row : {uint8_t{0u}, uint8_t{4u}, uint8_t{kRows - 1u}}) {
      WriteGrid(pattern);
      EXPECT_TRUE(transformation::ShiftRowRight(row, rotate).IsOk() &&
                  (ReadGrid() == ShiftedRow(pattern, row, 1, rotate)))
          << "a row must shift right on its own";
      WriteGrid(pattern);
      EXPECT_TRUE(transformation::ShiftRowLeft(row, rotate).IsOk() &&
                  (ReadGrid() == ShiftedRow(pattern, row, -1, rotate)))
          << "a row must shift left on its own";
    }
    for (uint8_t const column : {uint8_t{0u}, uint8_t{3u}, uint8_t{kColumns - 1u}}) {
      WriteGrid(pattern);
      EXPECT_TRUE(transformation::ShiftColumnDown(column, rotate).IsOk() &&
                  (ReadGrid() == ShiftedColumn(pattern, column, 1, rotate)))
          << "a column must shift down on its own";
      WriteGrid(pattern);
      EXPECT_TRUE(transformation::ShiftColumnUp(column, rotate).IsOk() &&
                  (ReadGrid() == ShiftedColumn(pattern, column, -1, rotate)))
          << "a column must shift up on its own";
    }
  }

  WriteGrid(pattern);
  EXPECT_TRUE((transformation::ShiftRowRight(kRows) == utl::IndexError::kOutOfRange) &&
              (transformation::ShiftRowLeft(kRows) == utl::IndexError::kOutOfRange))
      << "a row off the grid must be refused";
  EXPECT_TRUE((transformation::ShiftColumnDown(kColumns) == utl::IndexError::kOutOfRange) &&
              (transformation::ShiftColumnUp(kColumns) == utl::IndexError::kOutOfRange))
      << "and so must a column";
  EXPECT_EQ(ReadGrid(), pattern) << "with nothing moved";

  Display::GetInstance().Clear();
}

#if ANIMATIONS_SUPPORT_ROLL
namespace {

// One frame per task, the last of them the one that finishes: a roll of n steps takes n + 1
// tasks. The bound is a runaway's, not a measurement.
using FramesType = std::array<GridType, kColumns + 2u>;

// Runs the started animation to its end and returns how many frames it showed.
std::size_t RecordFrames(Animations& animations, FramesType& frames) {
  std::size_t number_of_frames{0u};
  while ((animations.GetState() == Animations::StateType::kPending) &&
         (number_of_frames < frames.size())) {
    animations.Task(true);
    frames[number_of_frames++] = ReadGrid();
  }
  return number_of_frames;
}

// Whether the frames are, step by step, those of a roll in `roll` through the word change.
bool ShowsRoll(FramesType const& frames, std::size_t number_of_frames, WordChangeType const& change,
               RollType roll) {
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

/*
 * Draws the word change to hour:minute, rolls it and checks every frame; marks in `seen` the way
 * it rolled.
 */
void CheckRollOfWordChange(Animations& animations, uint8_t hour, uint8_t minute,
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

}  // namespace
#endif

/*
 * The roll animation is what reaches the vertical shifts in the firmware, and which of its four
 * directions a word change takes is decided by the time. A single time - all the case for every
 * animation uses - is a single direction, so this one goes through the five-minute steps of
 * twelve hours and checks every step of every roll against the frame it should show. Which
 * direction a roll took is read off the frames rather than computed: the case is about the
 * rolling, and it should not break when the choice of direction is made differently.
 */
TEST(TransformationTest, RollAnimationRollsEveryWay) {
#if ANIMATIONS_SUPPORT_ROLL
  Animations& animations{Animations::GetInstance()};
  Clock::ModeType const clock_mode_before{Clock::GetInstance().GetMode()};
  std::array<bool, kNumberOfRolls> seen{};

  Clock::GetInstance().SetMode(Clock::ModeType::kWessi);
  animations.SetMode(Animations::ModeType::kFixed);

  for (uint8_t hour{0u}; hour < 12u; hour++) {
    for (uint8_t minute{0u}; minute < 60u; minute += 5u) {
      CheckRollOfWordChange(animations, hour, minute, seen);
    }
  }

  EXPECT_TRUE(seen[static_cast<uint8_t>(RollType::kRight)] &&
              seen[static_cast<uint8_t>(RollType::kLeft)])
      << "the roll must go right and left on some word change";
  EXPECT_TRUE(seen[static_cast<uint8_t>(RollType::kDown)] &&
              seen[static_cast<uint8_t>(RollType::kUp)])
      << "and down and up on some other";

  animations.SetAnimation(Animations::AnimationIdType::kNone);
  Clock::GetInstance().SetMode(clock_mode_before);
  Display::GetInstance().Clear();
#endif
}
