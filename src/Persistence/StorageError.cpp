// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of StorageError.
 */

#include "StorageError.h"

char const kStorageErrorGroup[] PROGMEM = "storage";

utl::ErrorTable<StorageError> const kStorageErrors PROGMEM{kStorageErrorGroup};
