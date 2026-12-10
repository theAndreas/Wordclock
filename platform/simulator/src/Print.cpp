// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Print's text in flash, which is RAM here.
 */

#include "arduino/Print.h"

#include "utl/flash_string_view.h"

size_t Print::print(__FlashStringHelper const* text) {
  size_t count{0u};
  if (text != nullptr) {
    for (char const character : utl::flash_string_view{text}) {
      count += write(static_cast<uint8_t>(character));
    }
  }
  return count;
}
