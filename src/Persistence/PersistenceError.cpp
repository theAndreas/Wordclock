// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of PersistenceError.
 */

#include "PersistenceError.h"

char const kPersistenceErrorGroup[] PROGMEM = "persistence";

utl::ErrorTable<PersistenceError> const kPersistenceErrors PROGMEM{kPersistenceErrorGroup};
