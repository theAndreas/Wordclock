// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of RealTimeClockError.
 */

#include "RealTimeClockError.h"

char const kRealTimeClockErrorGroup[] PROGMEM = "real-time-clock";

utl::ErrorTable<RealTimeClockError> const kRealTimeClockErrors PROGMEM{kRealTimeClockErrorGroup};
