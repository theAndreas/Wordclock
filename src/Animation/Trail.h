// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief A short trail that travels a path through every pixel and leaves the new time behind it.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_TRAIL_H_
#define WORDCLOCK_SRC_ANIMATION_TRAIL_H_

#include <stdint.h>

#include "ClockWords.h"
#include "Display.h"

/*!
 * \brief A short trail that travels a path through every pixel of the display and leaves the
 *        letters of the new time lit behind it, for the animations that differ in their path only.
 *
 * Its head lights the pixels of the path one after the other; its tail follows and turns off each
 * pixel it passes that is not a letter of the new time. A letter of the previous time therefore
 * goes out as the tail passes it.
 */
class Trail {
 public:
  /*!
   * \brief A path: the index of the pixel at `position`, for every position from 0 to
   *        DISPLAY_NUMBER_OF_LEDS - 1, each pixel once.
   */
  using PathType = Display::IndexType (*)(uint8_t position);

  /*! \brief Makes the trail at the start of its path, with no pixel lit yet. */
  constexpr Trail() = default;

  /*! \brief Puts the trail back at the start of its path. */
  void Reset();

  /*!
   * \brief Takes one step along `path`.
   *
   * A step lights the pixel at the head and moves the head on. Once the trail is `length` pixels
   * long, the step also turns off the pixel at its tail, unless that one is a letter of the new
   * time, and moves the tail on. The head stops at the last pixel of the path and the tail catches
   * up, so that a trail takes DISPLAY_NUMBER_OF_LEDS + `length` steps in all.
   *
   * It writes the pixels of Display and leaves showing them to Display::Show().
   *
   * \param[in] clock_words_table The words of the new time, as Clock::GetClockWords() returns them.
   * \param[in] path The path, the same on every step.
   * \param[in] length The length of the trail in pixels, the same on every step.
   * \return True while the trail is on its path; false on the step in which its tail left the last
   *         pixel.
   */
  [[nodiscard]] bool Step(ClockWords::WordsListType const& clock_words_table, PathType path,
                          uint8_t length);

 private:
  uint8_t head_{0u};
  uint8_t tail_{0u};
};

#endif  // WORDCLOCK_SRC_ANIMATION_TRAIL_H_
