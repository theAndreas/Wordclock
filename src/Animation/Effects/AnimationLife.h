// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The life animation: the previous time lives on by the rules of Conway's Game of Life.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONLIFE_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONLIFE_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "LetterChange.h"
#include "utl/status.h"

/*!
 * \brief The life animation: the letters of the previous time are the first generation of Conway's
 *        Game of Life; after a few generations the new time fades in over what is left of them.
 *
 * It lives in the first half, while GetState() returns kClearTime, and fades in the second, while
 * it returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationLife : public Animation {
 public:
  /*! \brief The most generations shown after the previous time. */
  static constexpr uint8_t kGenerations{12u};

  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationLife() = default;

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
   * In the first half a step shows the next generation: a dark pixel with three lit neighbours
   * lights up, a lit one with two or three stays lit, and any other is dark. Beyond the edge of the
   * display everything is dark. The half ends after kGenerations steps, or with the first that
   * changes nothing.
   *
   * In the second half a step dims every pixel that is lit and not part of the new time by one of
   * LetterChange::kSteps steps, and lights every letter of the new time that was dark one step
   * brighter. The last of them ends it.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  LetterChange letter_change_;
  uint8_t step_{0u};

  void Reset();
  void ClearTimeTask();
  void SetTimeTask();
  static bool ShowNextGeneration();
  static bool IsAliveNext(uint8_t column, uint8_t row);
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONLIFE_H_
