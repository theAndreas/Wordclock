// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The decode animation: letters flicker at random until those of the new time lock in.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONDECODE_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONDECODE_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "utl/status.h"

/*!
 * \brief The decode animation: letters flicker all over the display as if a code were being
 *        cracked, and those of the new time lock in one after the other.
 *
 * The previous time goes with the first step. The letters lock in from the top left, a row after
 * the other. It runs in one phase, while GetState() returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationDecode : public Animation {
 public:
  /*! \brief The steps from one letter that locks in to the next. */
  static constexpr uint8_t kStepsPerLetter{2u};

  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationDecode() = default;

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
   * A step lights the letters that have locked in and, of all the other pixels, about one in eight,
   * another choice on each step. Every kStepsPerLetter steps one more letter locks in, and the step
   * at which the last one does ends it.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  uint8_t step_{0u};

  void Reset();
  void SetTimeTask();
  [[nodiscard]] bool IsFlickering(uint8_t index) const;
  static constexpr uint8_t Scatter(uint8_t value) {
    // In unsigned: a 16-bit int does not hold the product of every two bytes.
    return static_cast<uint8_t>(static_cast<unsigned>(value) * kSelectHashFactor);
  }
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONDECODE_H_
