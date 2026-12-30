// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The heartbeat: a heart that beats in two pulses.
 */

#ifndef WORDCLOCK_SRC_SHOWPIECE_HEARTBEAT_H_
#define WORDCLOCK_SRC_SHOWPIECE_HEARTBEAT_H_

#include <stdint.h>

/*!
 * \brief The heartbeat: a heart in the middle of the display that swells twice, one pulse shortly
 *        after the other, and rests small and dim until the next beat.
 *
 * One of the pieces of Showpiece, which starts it, steps it and shows the display.
 *
 * The heart is in the colour of the display, the colour cycle's while that runs.
 */
class Heartbeat {
 public:
  /*!
   * \brief Starts the heartbeat with the first pulse of a beat, also while it runs.
   *
   * It draws nothing itself.
   */
  void Start() { step_ = 0u; }

  /*! \brief Clears the display and draws one step of the beat, which takes eight of them. */
  void Step();

 private:
  // The step of the beat that is drawn next.
  uint8_t step_{0u};
};

#endif  // WORDCLOCK_SRC_SHOWPIECE_HEARTBEAT_H_
