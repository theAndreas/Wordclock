// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of SystemError.
 */

#include "SystemError.h"

// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
char const kSystemErrorGroup[] PROGMEM = "system";

utl::ErrorTable<SystemError> const kSystemErrors PROGMEM{kSystemErrorGroup};
