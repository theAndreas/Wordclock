// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the firmware asks of a target, for the simulator: tables and text in flash and the
 *        Print that Utl's errors print through.
 *
 * The names are the Arduino core's, as the firmware and Utl are written against them. It pulls
 * the individual pieces together; Serial, which the simulator's console, console.h, is bound to,
 * comes last because it needs SerialShim.
 */

#ifndef WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_WORDCLOCKPLATFORM_H_
#define WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_WORDCLOCKPLATFORM_H_

// clang-format off
/*
 * Re-exported, all of them: this header exists to pull the pieces together, and what includes it
 * wants lives in them - `PROGMEM` above all. Without the pragma an include-cleaner credits
 * `PROGMEM` to arduino/Progmem.h, finds nothing of this header used directly, and offers to drop
 * the include. Taking that offer compiles, because the neighbouring headers include this one too -
 * and leaves the file resting on somebody else's include until the day that one goes.
 */
// IWYU pragma: begin_exports
#include "sim/SerialShim.h"

#include "arduino/Progmem.h"    // PROGMEM, F, pgm_read_*, memcpy_P and kin
#include "arduino/Print.h"      // Print, which Utl prints through
#include "arduino/Stream.h"     // Stream, which Utl reads through
// clang-format on
// IWYU pragma: end_exports

/*!
 * \brief The serial port, as Arduino's Serial: the one SerialShim, which writes into the window.
 *
 * Serial I/O goes to SerialShim, which writes it into the text controls of the PixelsFrame window
 * and hands typed lines back. Kept here rather than in a sub-header because it is specific to this
 * simulator, not to the Arduino API.
 *
 * On Arduino, Serial is an object of the core; here it is a macro for SerialShim::GetInstance(),
 * and it has only the functions the firmware calls, without begin().
 */
#define Serial SerialShim::GetInstance()  // NOLINT(readability-identifier-naming)

#endif  // WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_WORDCLOCKPLATFORM_H_
