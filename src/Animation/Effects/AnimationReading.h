// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The reading animation: the old words go and the new ones come a word at a time, in the
 *        order they are read.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONREADING_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONREADING_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "Display.h"
#include "utl/status.h"

/*!
 * \brief The reading animation: the words on the display go out one after the other from the top
 *        left, then the words of the new time come in the same way.
 *
 * It runs in two parts: while GetState() returns kClearTime the old words go, while it returns
 * kSetTime the new ones come. A word that both times share goes and comes back with the others.
 * AnimationTeletype brings the new words letter by letter instead, and takes no old word away.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationReading : public Animation {
 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationReading() = default;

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
   * While words are lit, a step clears the first of them in reading order: the run of lit pixels
   * a row holds from there, as no two words of a time touch in a row. The step that finds none
   * lit lights the first word of the new time instead, and each step after it the next one, a
   * word whole. The step after the last new word ends the animation.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  // Clearing, the pixel to look for the next lit one from; lighting, the one after the start of
  // the word lit last.
  Display::IndexType position_{0u};

  void Reset();
  void ClearTimeTask();
  void SetTimeTask();
  [[nodiscard]] Display::IndexType FindLitPixel() const;
  [[nodiscard]] display_words::WordIdType FindNextWord() const;
  static Display::IndexType ToStart(display_words::WordIdType word_id);
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONREADING_H_
