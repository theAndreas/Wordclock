// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The sand animation: the previous time trickles into a heap, and the new one rises out of
 *        it.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONSAND_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONSAND_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "utl/status.h"

/*!
 * \brief The sand animation: the letters of the previous time fall like grains of sand and pile up
 *        at the bottom; then the new time rises out of the heap.
 *
 * The grains fall in the first half, while GetState() returns kClearTime, and rise in the second,
 * while it returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationSand : public Animation {
 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationSand() = default;

  /*!
   * \brief Makes the animation idle and resets its progress.
   *
   * A running animation ends where it stands, and the display keeps what its last step drew.
   */
  void Init();

  /*!
   * \brief Starts the animation towards the time `hour`:`minute`.
   *
   * It draws nothing itself.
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
   * In the first half a step lets every grain with room below it fall by one row, straight down or,
   * where a grain lies there, to one side. The step that finds no grain left to fall begins the
   * second half.
   *
   * In the second half the letters of the new time start as a heap at the bottom, those of a column
   * on top of each other, and each step lifts every letter that is not in place yet by one row. The
   * step after the DISPLAY_NUMBER_OF_ROWS-th ends it.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  // The rows the letters of the new time have risen.
  uint8_t risen_{0u};

  void Reset();
  void ClearTimeTask();
  void SetTimeTask();
  static bool DropGrain(uint8_t column, uint8_t row);
  static bool MoveGrain(uint8_t column, uint8_t row, int8_t side);
  void DrawRisingColumn(uint8_t column) const;
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONSAND_H_
