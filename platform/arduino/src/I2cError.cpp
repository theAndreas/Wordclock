// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The name and the table of the group of I2cError.
 */

#include "I2cError.h"

// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
char const kI2cErrorGroup[] PROGMEM = "i2c";

utl::ErrorTable<I2cError> const kI2cErrors PROGMEM{kI2cErrorGroup};
