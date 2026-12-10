// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of IlluminanceError.
 */

#include "IlluminanceError.h"

char const kIlluminanceErrorGroup[] PROGMEM = "illuminance";

utl::ErrorTable<IlluminanceError> const kIlluminanceErrors PROGMEM{kIlluminanceErrorGroup};
