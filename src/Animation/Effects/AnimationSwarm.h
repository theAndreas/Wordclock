// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The swarm animation: the lit letters glide to the places of the new time.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONSWARM_H_
#define WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONSWARM_H_

#include <stdint.h>

#include "Animation.h"
#include "ClockWords.h"
#include "Display.h"
#include "utl/bitset.h"
#include "utl/status.h"

/*!
 * \brief The swarm animation: every lit letter of the previous time leaves its place and glides
 *        straight to one of the new time, all of them at once.
 *
 * The letters keep their order, from the top left, a row after the other. Where the new time has
 * more letters, some of the previous one split up; where it has fewer, some join. It runs in one
 * phase, while GetState() returns kSetTime.
 *
 * SetTime() starts it from whatever the display shows, and each Task() takes one step of it. The
 * last step clears the display, lights the words of the new time whole and makes the animation
 * idle.
 */
class AnimationSwarm : public Animation {
 public:
  /*! \brief The steps a letter takes to its new place. */
  static constexpr uint8_t kSteps{10u};

  /*! \brief Makes the animation, with GetState() kNone until Init(). */
  constexpr AnimationSwarm() = default;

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
   * A step moves every letter by one of kSteps parts of its way. The last part ends it, and so does
   * the first step if the display was dark.
   *
   * It writes the pixels of Display and leaves showing them to Show().
   */
  void Task();

 private:
  // A bit per pixel, by its index.
  using LettersType = utl::bitset<DISPLAY_NUMBER_OF_LEDS>;

  /*! \brief The way of a letter, as the indices of two pixels. */
  struct WayType {
    uint8_t from; /*!< The pixel it starts at. */
    uint8_t to;   /*!< The pixel of the new time it goes to. */
  };

  ClockWords::WordsListType clock_words_table_{{display_words::WordIdType::kNone}};
  // The letters the display showed at the start.
  LettersType previous_;
  uint8_t step_{0u};

  void Reset();
  void SetTimeTask();
  void DrawSwarm() const;
  [[nodiscard]] uint8_t ToPlaceOnWay(WayType way) const;
  [[nodiscard]] int8_t ToPartOfWay(int8_t distance) const;
};

#endif  // WORDCLOCK_SRC_ANIMATION_EFFECTS_ANIMATIONSWARM_H_
