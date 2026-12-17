// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The reels animation: each column turns like a reel, and the columns stop one after the
 *        other on the new time.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONREELS_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONREELS_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "utl/status.h"

/*!
 * \brief The reels animation: each column of the display turns down like the reel of a slot
 *        machine, and the reels stop from left to right on the new time.
 *
 * Every reel turns from the first step, the previous time going round on it. The leftmost one
 * starts at once to take in the new time from the top, a row a step, as AnimationRoll does
 * downwards, and stops when the new time stands in it; each reel right of it does the same
 * kStopDelay steps later. It runs in one part, while GetState() returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationReels : public Animation {
 public:
  /*! \brief The steps between the stops of two neighbouring reels. */
  static constexpr uint8_t kStopDelay{2u};

  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationReels() = default;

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
   * A step moves every reel that has not stopped one row down. A reel that has not started to take
   * the new time brings its bottom pixel in again at the top; one that has lights at the top the
   * pixel of the new time that ends up furthest from it. The reel of column n stops after
   * n * kStopDelay + DISPLAY_NUMBER_OF_ROWS steps, and the step after the last one stopped ends
   * the animation.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  uint8_t step_{0u};

  void Reset();
  void SetTimeTask();
  void TurnReel(uint8_t column);
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONREELS_H_
