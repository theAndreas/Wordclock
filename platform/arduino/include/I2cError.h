// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why a transfer on the I2C bus failed.
 */

#ifndef WORDCLOCK_PLATFORM_ARDUINO_INCLUDE_I2CERROR_H_
#define WORDCLOCK_PLATFORM_ARDUINO_INCLUDE_I2CERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why a transfer on the I2C bus failed. */
enum class I2cError : uint8_t {
  kNotOpen,       /*!< The core did not open the bus. */
  kNoAcknowledge, /*!< The device did not acknowledge its address or a byte. */
  kShortRead,     /*!< The device handed over fewer bytes than were asked for. */
};

/*!
 * \brief The name of the group, `"i2c"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kI2cErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of an I2cError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(I2cError) { return utl::ErrorGroup{kI2cErrorGroup}; }

#endif  // WORDCLOCK_PLATFORM_ARDUINO_INCLUDE_I2CERROR_H_
