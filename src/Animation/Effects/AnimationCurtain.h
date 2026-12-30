// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The curtain animation: two halves close over the previous time and open on the new one.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONCURTAIN_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONCURTAIN_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "Display.h"
#include "utl/status.h"

/*!
 * \brief The curtain animation: a dark curtain closes from both sides over the previous time, then
 *        opens again on the new one; the hem of each half is a lit column.
 *
 * It closes in the first half, while GetState() returns kClearTime, and opens in the second, while
 * it returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationCurtain : public Animation {
 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationCurtain() = default;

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
   * A step moves both hems one column. While the curtain closes, they go from the outermost columns
   * to the middle, and the columns behind them go dark; on an odd number of columns they meet in
   * the one in the middle. While it opens, they go back to the edges, and the columns between them
   * show the new time. The step after the hems are back at the edges ends it.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  // Where the hems meet, counted from the edge of each half.
  static constexpr uint8_t kMiddle{(DISPLAY_NUMBER_OF_COLUMNS - 1u) / 2u};

  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  // The column of the hem, counted from the edge of its half.
  uint8_t hem_{0u};

  void Reset();
  void ClearTimeTask();
  void SetTimeTask();
  static uint8_t ToDistanceFromEdge(uint8_t column);
  static void DrawColumn(uint8_t column, bool is_lit);
  void UncoverColumn(uint8_t column) const;
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONCURTAIN_H_
