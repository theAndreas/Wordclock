// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The spiral animation: a short trail winds from the edge to the centre and leaves the new
 *        time behind it.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONSPIRAL_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONSPIRAL_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "Display.h"
#include "Trail.h"
#include "utl/status.h"

// The configuration: what a build chooses, which docs/conventions.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
#define ANIMATION_SPIRAL_LENGTH 8u /*!< The length of the spiral's trail in pixels. */
// NOLINTEND(cppcoreguidelines-macro-usage)

/*!
 * \brief The spiral animation: a short trail winds from the top left corner clockwise along the
 *        edge and inwards to the centre, and leaves the letters of the new time lit behind it.
 *
 * It is AnimationSnake on another path: a letter of the previous time goes out as the tail passes
 * it. It runs in one part, while GetState() returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationSpiral : public Animation {
 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationSpiral() = default;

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
   * A step is one of Trail::Step(), along ToSpiral() and ANIMATION_SPIRAL_LENGTH pixels long: the
   * step in which the tail leaves the centre ends it, DISPLAY_NUMBER_OF_LEDS +
   * ANIMATION_SPIRAL_LENGTH steps in all.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

  /*!
   * \brief Returns the pixel at `position` on the spiral.
   *
   * The spiral runs along the edge of the display clockwise from the top left corner, then along
   * the edge of the rectangle inside it, ring by ring, and ends in the centre.
   *
   * \param[in] position The position on the spiral, from 0 to DISPLAY_NUMBER_OF_LEDS - 1.
   * \return The index of the pixel; DISPLAY_NUMBER_OF_LEDS, off the grid, for a `position` past the
   *         end of the spiral.
   */
  static Display::IndexType ToSpiral(uint8_t position);

 private:
  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  Trail trail_;

  void Reset();
  static Display::IndexType ToRingPixel(uint8_t ring, uint8_t position);
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONSPIRAL_H_
