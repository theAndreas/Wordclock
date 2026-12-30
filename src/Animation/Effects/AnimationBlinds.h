// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The blinds animation: neighbouring rows slide in opposite directions and bring the new
 *        time.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONBLINDS_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONBLINDS_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "utl/status.h"

/*!
 * \brief The blinds animation: the rows slide out of the display, every other one to the other
 *        side, and the new time slides in behind the previous one.
 *
 * The rows counted even from 0 slide to the left, the odd ones to the right. It runs in one phase,
 * while GetState() returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationBlinds : public Animation {
 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationBlinds() = default;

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
   * A step slides every row by one column and lights the pixel of the new time that comes in at the
   * freed end. After DISPLAY_NUMBER_OF_COLUMNS steps the new time is in place, and the step after
   * that ends it.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  uint8_t step_{0u};

  void Reset();
  void SetTimeTask();
  void SlideRow(uint8_t row) const;
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONBLINDS_H_
