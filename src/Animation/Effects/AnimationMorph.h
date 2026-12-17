// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The morph animation: what stays stays, the old words fade out and the new ones fade in.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONMORPH_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONMORPH_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "Display.h"
#include "utl/array.h"
#include "utl/status.h"

/*!
 * \brief The morph animation: the letters the previous and the new time share stay lit, the letters
 *        only the previous one has fade out, and then those only the new one has fade in.
 *
 * From one time to the next a word clock mostly changes a word or two, and this is the animation
 * that shows only that change. In the first half, while GetState() returns kClearTime, the
 * letters that go dim step by step down to dark. In the second half, while it returns kSetTime,
 * the letters that come light up step by step to the brightness of the display. A half with no
 * letter to change is skipped.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationMorph : public Animation {
 private:
  /* The steps of each half, from the brightness of the display to dark or back */
  static constexpr uint8_t kStepsPerHalf{16u};
  /* The brightness of a pixel lit without one of its own, as Display::SetPixel() takes it */
  static constexpr uint8_t kLevelFull{255u};

  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  /*
   * The letters the display showed when the animation started, bit n of a row for column n.
   * Kept rather than read back: a letter fading in is lit as well, and only this tells it from
   * one that stays.
   */
  utl::array<Display::PixelRowType, DISPLAY_NUMBER_OF_ROWS> previous_rows_{};
  uint8_t step_{0u};

  void Reset();
  void ClearTimeTask();
  void SetTimeTask();

  [[nodiscard]] bool WasPixelLit(uint8_t column, uint8_t row) const;
  [[nodiscard]] bool IsPixelGoing(uint8_t column, uint8_t row) const;
  [[nodiscard]] bool IsPixelComing(uint8_t column, uint8_t row) const;
  static uint8_t CalcLevel(uint8_t steps_lit);

 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationMorph() = default;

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
   * A step of the first half dims every letter that is lit and not part of the new time by one
   * of kStepsPerHalf steps; the last step turns them off and starts the second half. A step of
   * the second half lights every letter of the new time that was not lit at the start one step
   * brighter; the step that reaches the brightness of the display ends it. A half in which no
   * letter changes is passed over: the step that would begin it begins the second half
   * instead, or ends the animation.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONMORPH_H_
