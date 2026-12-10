// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of ClockError.
 */

#include "ClockError.h"

char const kClockErrorGroup[] PROGMEM = "clock";

utl::ErrorTable<ClockError> const kClockErrors PROGMEM{kClockErrorGroup};
