// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of SystemError.
 */

#include "SystemError.h"

char const kSystemErrorGroup[] PROGMEM = "system";

utl::ErrorTable<SystemError> const kSystemErrors PROGMEM{kSystemErrorGroup};
