// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the firmware asks of a target: tables and text in flash and the Print that Utl's
 *        errors print through.
 *
 * On this backend the Arduino core provides both. Arduino.h beside this header includes the core's
 * and binds Serial to WordclockSerial, which this backend's console, console.h, prints to and
 * reads from.
 */

#ifndef WORDCLOCK_PLATFORM_RP2350_INCLUDE_WORDCLOCKPLATFORM_H_
#define WORDCLOCK_PLATFORM_RP2350_INCLUDE_WORDCLOCKPLATFORM_H_

#include "Arduino.h"  // IWYU pragma: export

#endif  // WORDCLOCK_PLATFORM_RP2350_INCLUDE_WORDCLOCKPLATFORM_H_
