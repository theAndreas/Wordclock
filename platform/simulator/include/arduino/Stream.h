// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Where text is read from, as Arduino's Stream: the part of it that Utl reads through.
 */

#ifndef WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_STREAM_H_
#define WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_STREAM_H_

#include "arduino/Print.h"

/*!
 * \brief Where text is read from, as Arduino's Stream: the part of it that Utl reads through.
 *
 * Utl's reader of a command line reads from a Stream, and its source is compiled into the
 * simulator whether the firmware reads one or not. SerialShim is not one: the firmware reads
 * through Serial's own functions, as on the AVR. It derives from Print, as the core's does.
 */
class Stream : public Print {
 public:
  /*! \brief Not copied: what derives from it is the one serial port. */
  Stream(Stream const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Stream& operator=(Stream const&) = delete;

  /*!
   * \brief Reads one byte.
   *
   * \return The byte, or -1 when none is waiting.
   */
  virtual int read() = 0;  // NOLINT(readability-identifier-naming)

 protected:
  Stream() = default;
  ~Stream() = default;
};

#endif  // WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_STREAM_H_
