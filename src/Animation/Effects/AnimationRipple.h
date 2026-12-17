// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The ripple animation: a ring travels out from the centre and leaves the new time behind.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONRIPPLE_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONRIPPLE_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "utl/status.h"

/*!
 * \brief The ripple animation: a lit ring travels out from the centre of the display; inside it the
 *        new time stands, outside it the previous one.
 *
 * The ring is round, about a pixel wide, and grows by half a pixel each step. It runs in one
 * phase, while GetState() returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationRipple : public Animation {
 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationRipple() = default;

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
   * Step n, counted from 0, measures each pixel's distance from the centre of the display in half
   * pixels. A pixel nearer than n shows the new time, one from n to n + 2 is lit as the ring, and
   * one further out is left as it is. The step that finds no pixel left outside n ends it.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  /* The squares of the inner and the outer radius of the ring, in half pixels */
  struct RingType {
    unsigned inner;
    unsigned outer;
  };

  /* The width of the ring, in half pixels: one pixel, so that the ring is closed */
  static constexpr uint8_t kRingWidth{2u};

  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  /* The inner radius of the ring, in half pixels */
  uint8_t radius_{0u};

  void Reset();
  void SetTimeTask();
  [[nodiscard]] bool DrawPixel(uint8_t column, uint8_t row, RingType ring) const;
  static RingType ToRing(uint8_t radius);
  static unsigned DistanceSquared(uint8_t column, uint8_t row);
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONRIPPLE_H_
