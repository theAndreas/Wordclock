// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of DisplayManagerError.
 */

#include "DisplayManagerError.h"

char const kDisplayManagerErrorGroup[] PROGMEM = "display-manager";

utl::ErrorTable<DisplayManagerError> const kDisplayManagerErrors PROGMEM{kDisplayManagerErrorGroup};
