// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The flash accessors under the name a core without avr/pgmspace.h gives them, as the
 *        ESP32's does: the name Utl asks for where there is no avr/pgmspace.h, as on the host.
 */

#ifndef WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_PGMSPACE_H_
#define WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_PGMSPACE_H_

#include "arduino/Progmem.h"  // IWYU pragma: export

#endif  // WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_PGMSPACE_H_
