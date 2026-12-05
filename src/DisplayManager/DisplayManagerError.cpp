// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of DisplayManagerError.
 */

#include "DisplayManagerError.h"

// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
char const kDisplayManagerErrorGroup[] PROGMEM = "display-manager";

utl::ErrorTable<DisplayManagerError> const kDisplayManagerErrors PROGMEM{kDisplayManagerErrorGroup};
