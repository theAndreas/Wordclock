// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of OverlayError.
 */

#include "OverlayError.h"

char const kOverlayErrorGroup[] PROGMEM = "overlay";

utl::ErrorTable<OverlayError> const kOverlayErrors PROGMEM{kOverlayErrorGroup};
