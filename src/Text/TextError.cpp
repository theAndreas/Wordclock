// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of TextError.
 */

#include "TextError.h"

char const kTextErrorGroup[] PROGMEM = "text";

utl::ErrorTable<TextError> const kTextErrors PROGMEM{kTextErrorGroup};
