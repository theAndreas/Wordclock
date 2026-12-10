// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of TemperatureError.
 */

#include "TemperatureError.h"

char const kTemperatureErrorGroup[] PROGMEM = "temperature";

utl::ErrorTable<TemperatureError> const kTemperatureErrors PROGMEM{kTemperatureErrorGroup};
