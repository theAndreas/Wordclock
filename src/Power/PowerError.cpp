// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of PowerError.
 */

#include "PowerError.h"

char const kPowerErrorGroup[] PROGMEM = "power";

utl::ErrorTable<PowerError> const kPowerErrors PROGMEM{kPowerErrorGroup};
