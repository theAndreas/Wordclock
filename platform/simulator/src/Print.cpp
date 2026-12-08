// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Print's text in flash, which is RAM here.
 */

#include "arduino/Print.h"

size_t Print::print(__FlashStringHelper const* text) {
  size_t count{0u};
  if (text != nullptr) {
    char const* address{reinterpret_cast<char const*>(text)};
    // Read through pgm_read_byte() at its address, as on the AVR, where no view reads flash.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    for (char character{static_cast<char>(pgm_read_byte(address))}; character != '\0';
         character = static_cast<char>(pgm_read_byte(++address))) {
      count += write(static_cast<uint8_t>(character));
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  }
  return count;
}
