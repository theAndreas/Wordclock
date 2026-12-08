// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the collapse animation.
 */

#include "AnimationCollapse.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"

void AnimationCollapse::Init() {
  Animation::Init(StateType::kIdle);
  /* a run in ModeType::kFixed starts from here without the animation being made anew */
  Reset();
}

utl::Status AnimationCollapse::SetTime(uint8_t hour, uint8_t minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    step_ = 0u;
    direction_ = static_cast<DirectionType>(SelectByTime(hour, minute, kNumberOfDirections));
    // the previous time is on the display and is what collapses first. An empty
    // display simply finishes that phase on its first task.
    state_ = StateType::kClearTime;
  }
  return return_value;
}

void AnimationCollapse::Task() {
  if (state_ == StateType::kClearTime) {
    ClearTimeTask();
  } else if (state_ == StateType::kSetTime) {
    SetTimeTask();
  } else {
    // Idle, or not initialised yet: there is no step to take.
  }
}

void AnimationCollapse::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  step_ = 0u;
  expand_steps_ = 1u;
  direction_ = DirectionType::kToLeft;
}

void AnimationCollapse::ClearTimeTask() {
  bool moved{false};

  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    if (CollapseRow(static_cast<uint8_t>(row))) {
      moved = true;
    }
  }

  /* nothing moved any more, so every row is a solid block at the edge of the direction */
  if (!moved) {
    step_ = 0u;
    expand_steps_ = CalcExpandSteps();
    state_ = StateType::kSetTime;
  }
}

bool AnimationCollapse::CollapseRow(uint8_t row) {
  bool moved{false};

  /*
   * Scanned towards the target edge on purpose: a pixel that just moved frees the
   * place for the next one behind it, so a whole word slides by one column per frame
   * instead of collapsing into a single pixel.
   */
  if (direction_ == DirectionType::kToLeft) {
    for (uint_fast8_t column{1u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (Display::GetInstance().GetPixel(static_cast<uint8_t>(column), row) &&
          !Display::GetInstance().GetPixel(static_cast<uint8_t>(column - 1u), row)) {
        Display::GetInstance().ClearPixel(static_cast<uint8_t>(column), row);
        Display::GetInstance().SetPixel(static_cast<uint8_t>(column - 1u), row);
        moved = true;
      }
    }
  } else {
    for (int8_t column{DISPLAY_NUMBER_OF_COLUMNS - 2}; column >= 0; column--) {
      if (Display::GetInstance().GetPixel(static_cast<uint8_t>(column), row) &&
          !Display::GetInstance().GetPixel(static_cast<uint8_t>(column + 1), row)) {
        Display::GetInstance().ClearPixel(static_cast<uint8_t>(column), row);
        Display::GetInstance().SetPixel(static_cast<uint8_t>(column + 1), row);
        moved = true;
      }
    }
  }

  return moved;
}

void AnimationCollapse::SetTimeTask() {
  Display::GetInstance().Clear();

  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    uint8_t const letters_of_row{CountLettersOfRow(static_cast<uint8_t>(row))};
    uint8_t letter_index{0u};

    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      if (IsPixelPartOfClockWords(clock_words_table_, static_cast<uint8_t>(column),
                                  static_cast<uint8_t>(row))) {
        Display::GetInstance().SetPixel(
            CalcColumn(static_cast<uint8_t>(column), CalcBlockColumn(letter_index, letters_of_row)),
            static_cast<uint8_t>(row));
        letter_index++;
      }
    }
  }

  /* the last step draws the letters exactly in place, only then it is done */
  if (step_ < expand_steps_) {
    step_++;
  } else {
    FinishWithClockWords(clock_words_table_);
    Reset();
  }
}

uint8_t AnimationCollapse::CalcColumn(uint8_t final_column, uint8_t block_column) const {
  /*
   * Interpolates between the position in the block and the final one, which needs no
   * memory of where a letter currently is. Split by direction to stay unsigned: the
   * block is left of the final position in one and right of it in the other.
   */
  uint8_t const remaining_steps{static_cast<uint8_t>(expand_steps_ - step_)};

  if (block_column > final_column) {
    return static_cast<uint8_t>(
        final_column + (((block_column - final_column) * remaining_steps) / expand_steps_));
  }

  return static_cast<uint8_t>(final_column -
                              (((final_column - block_column) * remaining_steps) / expand_steps_));
}

uint8_t AnimationCollapse::CalcBlockColumn(uint8_t letter_index, uint8_t letters_of_row) const {
  /*
   * Where a letter sits while the row is one solid block. Counting the letters of the
   * row up front keeps this a plain calculation, so both directions come out of one
   * ascending loop instead of two mirrored ones.
   */
  if (direction_ == DirectionType::kToLeft) {
    return letter_index;
  }

  return static_cast<uint8_t>(DISPLAY_NUMBER_OF_COLUMNS - letters_of_row + letter_index);
}

uint8_t AnimationCollapse::CountLettersOfRow(uint8_t row) const {
  uint8_t letters{0u};

  for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    if (IsPixelPartOfClockWords(clock_words_table_, static_cast<uint8_t>(column), row)) {
      letters++;
    }
  }

  return letters;
}

// The furthest any letter of the row moves between its place and the block.
uint8_t AnimationCollapse::CalcLongestWayOfRow(uint8_t row) const {
  uint8_t const letters_of_row{CountLettersOfRow(row)};
  uint8_t letter_index{0u};
  uint8_t longest_way{0u};

  for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
    if (IsPixelPartOfClockWords(clock_words_table_, static_cast<uint8_t>(column), row)) {
      uint8_t const block_column{CalcBlockColumn(letter_index, letters_of_row)};
      uint8_t const way{static_cast<uint8_t>((block_column > column) ? (block_column - column)
                                                                     : (column - block_column))};
      if (way > longest_way) {
        longest_way = way;
      }
      letter_index++;
    }
  }

  return longest_way;
}

uint8_t AnimationCollapse::CalcExpandSteps() const {
  uint8_t longest_way{0u};

  for (uint_fast8_t row{0u}; row < DISPLAY_NUMBER_OF_ROWS; row++) {
    uint8_t const way{CalcLongestWayOfRow(static_cast<uint8_t>(row))};
    if (way > longest_way) {
      longest_way = way;
    }
  }

  // never zero: CalcColumn() divides by it, and a picture that needs no movement at
  // all is then drawn once and done
  if (longest_way == 0u) {
    return 1u;
  }

  return longest_way;
}
