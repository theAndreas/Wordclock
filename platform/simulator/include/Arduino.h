// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The Arduino core's name for WordclockPlatform.h, which Utl includes.
 *
 * Utl is an Arduino library and includes `<Arduino.h>` for `PROGMEM`, the `Print` its errors
 * print through and the `Stream` its command reader reads from. The simulator has no Arduino core,
 * so the name leads to its stand-ins. The firmware includes WordclockPlatform.h.
 */

#ifndef WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_H_
#define WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_H_

#include "WordclockPlatform.h"  // IWYU pragma: export

#endif  // WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_H_
