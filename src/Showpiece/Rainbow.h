// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The rainbow: a wave of colours that runs over the whole display.
 */

#ifndef WORDCLOCK_SRC_SHOWPIECE_RAINBOW_H_
#define WORDCLOCK_SRC_SHOWPIECE_RAINBOW_H_

#include <stdint.h>

/*!
 * \brief The rainbow: every pixel lit, each diagonal in a hue of its own, and the hues running from
 *        the upper left to the lower right.
 *
 * One of the pieces of Showpiece, which starts it, steps it and shows the display.
 *
 * The hues are those of ColorCycle, at the brightness of the display; the colour set is not used.
 */
class Rainbow {
 public:
  /*!
   * \brief Starts the rainbow with red in the upper left corner, also while it runs.
   *
   * It draws nothing itself.
   */
  void Start() { hue_of_corner_ = 0u; }

  /*! \brief Draws one step of the rainbow, in which each hue moves on by a pixel. */
  void Step();

 private:
  // The wheel of 256 hues closes by the overflow, as ColorCycle's does.
  uint8_t hue_of_corner_{0u};
};

#endif  // WORDCLOCK_SRC_SHOWPIECE_RAINBOW_H_
