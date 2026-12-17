// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The crossfade animation: the old words fade out while the new ones fade in.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONCROSSFADE_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONCROSSFADE_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "LetterChange.h"
#include "utl/status.h"

/*!
 * \brief The crossfade animation: the letters only the previous time has fade out while those only
 *        the new one has fade in, and the letters both share stay lit.
 *
 * The previous time turns into the new one directly: unlike AnimationFade the display never goes
 * dark, and unlike AnimationMorph the letters that come do not wait for those that go. It runs
 * in one phase, while GetState() returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationCrossfade : public Animation {
 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationCrossfade() = default;

  /*!
   * \brief Makes the animation idle and resets its progress.
   *
   * A running animation ends where it stands, and the display keeps what its last step drew.
   */
  void Init();

  /*!
   * \brief Starts the animation towards the time `hour`:`minute`.
   *
   * It draws nothing itself. It takes note of the letters the display shows, which are what the
   * animation starts from.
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
   * A step dims every letter that is lit and not part of the new time by one of
   * LetterChange::kSteps steps, and lights every letter of the new time that was not lit at the
   * start one step brighter. The step that reaches the brightness of the display ends it, and so
   * does the first step if no letter changes.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  LetterChange letter_change_;
  uint8_t step_{0u};

  void Reset();
  void FadeTask();
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONCROSSFADE_H_
