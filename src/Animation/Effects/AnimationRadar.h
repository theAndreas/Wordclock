// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The radar animation: a beam turns once around the centre and leaves the new time behind.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONRADAR_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONRADAR_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "utl/status.h"

/*!
 * \brief The radar animation: a lit beam turns once around the centre of the display, clockwise
 *        from the top, with a trail that fades behind it; the letters of the new time stay lit.
 *
 * Ahead of the beam the display keeps the previous time. It runs in one phase, while GetState()
 * returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationRadar : public Animation {
 public:
  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationRadar() = default;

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
   * Step n, counted from 0, turns the front of the beam to direction n of the 64 of a turn. A
   * pixel is lit in full for the 4 steps from the one that reaches it. Then a letter of the new
   * time stays lit, and any other pixel fades over 16 steps and goes dark. The step after the
   * trail of the last direction, the 85th, ends it.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  /*! \brief Where a pixel lies in its quarter turn, by its offsets from the two axes. */
  struct QuarterType {
    uint8_t covered; /*!< How far it is from the axis the quarter starts on, in half pixels. */
    uint8_t left;    /*!< How far it is from the axis the quarter ends on, in half pixels. */
  };

  // The directions of a quarter turn.
  static constexpr uint8_t kDirectionsPerQuarter{16u};
  // The directions of a whole turn.
  static constexpr uint8_t kDirections{4u * kDirectionsPerQuarter};
  // How many directions the beam covers: about a pixel and a half at the edge.
  static constexpr uint8_t kBeamWidth{4u};
  // How many directions the trail behind the beam covers, a quarter turn.
  static constexpr uint8_t kTrailLength{16u};
  // How much brighter the trail is per direction nearer the beam; 128 right behind it.
  static constexpr uint8_t kTrailBrightnessStep{8u};
  // The steps that draw: a turn, and the beam and the trail behind its last direction.
  static constexpr uint8_t kSteps{kDirections + kBeamWidth + kTrailLength};

  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  uint8_t step_{0u};

  void Reset();
  void SetTimeTask();
  void DrawPixel(uint8_t column, uint8_t row) const;
  static uint8_t ToDirection(uint8_t column, uint8_t row);
  static uint8_t ToShareOfQuarter(QuarterType quarter);
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONRADAR_H_
