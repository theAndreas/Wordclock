// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of TimerError.
 */

#include "TimerError.h"

char const kTimerErrorGroup[] PROGMEM = "timer";

utl::ErrorTable<TimerError> const kTimerErrors PROGMEM{kTimerErrorGroup};
