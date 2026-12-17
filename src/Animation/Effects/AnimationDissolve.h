// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The dissolve animation: the pixels turn from the old time to the new one, one at a time.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONDISSOLVE_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONDISSOLVE_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "Display.h"
#include "utl/bit.h"
#include "utl/status.h"

/*!
 * \brief The dissolve animation: the pixels the two times differ in turn from the previous time to
 *        the new one, one at a time and scattered over the display.
 *
 * The order varies from one word change to the next, and the same time always dissolves the same.
 * It runs in one phase, while GetState() returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationDissolve : public Animation {
 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationDissolve() = default;

  /*!
   * \brief Makes the animation idle and resets its progress.
   *
   * A running animation ends where it stands, and the display keeps what its last step drew.
   */
  void Init();

  /*!
   * \brief Starts the animation towards the time `hour`:`minute`.
   *
   * It draws nothing itself. It derives the order of the pixels from `hour` and `minute`.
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
   * A step turns the next pixel in the order that is lit and not part of the new time off, or the
   * next that is part of it and dark on; a pixel that already shows the new time is passed over.
   * The step that finds no pixel left to turn ends it, so a time with nothing to change ends on
   * the first.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  /* The positions of the order, every value of a hash: those past the last pixel are passed over */
  static constexpr uint16_t kNumberOfPositions{utl::Bit<uint16_t>::ToMask(kHashBits)};
  /* The odd factor of the hash in ToIndex() */
  static constexpr uint8_t kOrderHashFactor{181u};

  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  /* The next position of the order, up to kNumberOfPositions once every one is taken */
  uint16_t position_{0u};
  /* Varies the order from one word change to the next, see ToIndex() */
  uint8_t seed_{0u};

  void Reset();
  void SetTimeTask();
  [[nodiscard]] bool TurnPixel(Display::IndexType index) const;
  [[nodiscard]] Display::IndexType ToIndex(uint8_t position) const;
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONDISSOLVE_H_
