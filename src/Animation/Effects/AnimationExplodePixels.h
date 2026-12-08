// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The explode-pixels animation: the old time is pulled into the centre, the new one expands.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONEXPLODEPIXELS_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONEXPLODEPIXELS_H_

#include <stdint.h>

#include "Animation.h"
#include "Arduino.h"
#include "ClockWords.h"
#include "Display.h"
#include "Display/display_words.h"
#include "DisplayPixels.h"
#include "utl/status.h"

/*!
 * \brief The explode-pixels animation: the previous time is pulled into the centre, all of its
 *        pixels at once, until only the centre is lit; then the new time expands out of the centre
 *        the same way.
 *
 * The centre is the pixel at column kColumnCenter and row kRowCenter. In the first half, while
 * GetState() returns kClearTime, every lit pixel moves one column and one row towards it per step,
 * each only as far as the centre column and the centre row; after kShiftCounterMaxValue steps
 * every pixel of the grid has arrived. In the second half, while it returns kSetTime, each step
 * draws the new time anew, one column and one row closer to its place: every pixel the same count
 * of columns and rows short of it, towards the centre, and the centre lit.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationExplodePixels : public Animation {
 public:
  /*! \brief The steps of the first half, each one column and one row towards the centre. */
  static constexpr uint8_t kShiftCounterMaxValue{5u};
  /*! \brief The column of the centre, DISPLAY_NUMBER_OF_COLUMNS / 2. */
  static constexpr uint8_t kColumnCenter{DISPLAY_NUMBER_OF_COLUMNS / 2u};
  /*! \brief The row of the centre, DISPLAY_NUMBER_OF_ROWS / 2. */
  static constexpr uint8_t kRowCenter{DISPLAY_NUMBER_OF_ROWS / 2u};

 private:
  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  uint8_t shift_counter_{0u};

  void Reset();
  static void ClearTimeTask();
  void SetTimeTask();
  void SetStateToSetTime();

  static void ShiftQuadrants(DisplayPixels& pixels, uint8_t number_of_shifts);

  static void ShiftQuadrantUpperLeft();
  static void ShiftQuadrantUpperRight();
  static void ShiftQuadrantLowerLeft();
  static void ShiftQuadrantLowerRight();

  static void ShiftDownRight(uint8_t column, uint8_t row);
  static void ShiftDownLeft(uint8_t column, uint8_t row);
  static void ShiftUpRight(uint8_t column, uint8_t row);
  static void ShiftUpLeft(uint8_t column, uint8_t row);

  // The shift as a template argument and not a function pointer: LTO kept a call through the
  // pointer, and that is a call no analysis of the AVR's stack can follow.
  template <void (*Shift)(uint8_t column, uint8_t row)>
  static void ShiftIfLit(uint8_t column, uint8_t row);
  static void ClearOldAndSetNewPixel(uint8_t column_old, uint8_t row_old, uint8_t column_new,
                                     uint8_t row_new);

  // The quadrant loops count down past 0 to end, so their variables are signed. Inside the
  // loop they never are negative, which is what makes this exact.
  static constexpr uint8_t ToCoordinate(int8_t value) { return static_cast<uint8_t>(value); }
  static void SetNewPixel(uint8_t column_old, uint8_t row_old, uint8_t column_new, uint8_t row_new);

  static uint8_t ShiftLeft(uint8_t column, uint8_t number_of_shifts) {
    return ((static_cast<int16_t>(column) - number_of_shifts) > kColumnCenter)
               ? static_cast<uint8_t>(column - number_of_shifts)
               : kColumnCenter;
  }
  static uint8_t ShiftRight(uint8_t column, uint8_t number_of_shifts) {
    return ((static_cast<uint16_t>(column) + number_of_shifts) < kColumnCenter)
               ? static_cast<uint8_t>(column + number_of_shifts)
               : kColumnCenter;
  }
  static uint8_t ShiftUp(uint8_t row, uint8_t number_of_shifts) {
    return ((static_cast<int16_t>(row) - number_of_shifts) > kRowCenter)
               ? static_cast<uint8_t>(row - number_of_shifts)
               : kRowCenter;
  }
  static uint8_t ShiftDown(uint8_t row, uint8_t number_of_shifts) {
    return ((static_cast<uint16_t>(row) + number_of_shifts) < kRowCenter)
               ? static_cast<uint8_t>(row + number_of_shifts)
               : kRowCenter;
  }
  // A column moved that many steps towards the centre column; the centre column stays.
  static uint8_t ShiftColumnTowardsCenter(uint8_t column, uint8_t number_of_shifts) {
    if (column < kColumnCenter) {
      return ShiftRight(column, number_of_shifts);
    }
    if (column > kColumnCenter) {
      return ShiftLeft(column, number_of_shifts);
    }
    return column;
  }
  // A row moved that many steps towards the centre row; the centre row stays.
  static uint8_t ShiftRowTowardsCenter(uint8_t row, uint8_t number_of_shifts) {
    if (row < kRowCenter) {
      return ShiftDown(row, number_of_shifts);
    }
    if (row > kRowCenter) {
      return ShiftUp(row, number_of_shifts);
    }
    return row;
  }

  void SetTime(DisplayPixels& pixels) {
    for (display_words::WordIdType const word_id : clock_words_table_) {
      pixels.SetWord(word_id);
    }
  }

 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationExplodePixels() = default;

  /*!
   * \brief Makes the animation idle and resets its progress.
   *
   * A running animation ends where it stands, and the display keeps what its last step drew.
   */
  void Init();

  /*!
   * \brief Starts the animation towards the time `hour`:`minute`.
   *
   * It lights the centre pixel.
   *
   * \param[in] hour The hour, 0 to 23.
   * \param[in] minute The minute, 0 to 59.
   * \return Ok, or ClockError::kInvalidTime if `hour` is above 23 or `minute` above 59, and the
   *         animation is then left as it was, or AnimationError::kBusy if it is not idle; a running
   *         one then runs on, but ends on the words of `hour`:`minute`.
   */
  utl::Status SetTime(uint8_t hour, uint8_t minute);

  /*!
   * \brief Takes one step of the animation; does nothing while it is idle.
   *
   * A step of the first half moves every lit pixel one column and one row towards the centre;
   * kShiftCounterMaxValue steps in all. The step after them clears the display, starts the
   * second half and draws the new time kShiftCounterMaxValue - 1 columns and rows short of its
   * place. Each further step draws it one column and one row closer, and the step after the one
   * that draws it a column and a row short ends it: 2 * kShiftCounterMaxValue steps in all.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONEXPLODEPIXELS_H_
