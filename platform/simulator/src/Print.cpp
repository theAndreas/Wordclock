// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Print's text in flash, which is RAM here, and its numbers.
 */

#include "arduino/Print.h"

#include <stddef.h>
#include <stdint.h>

#include "utl/array.h"
#include "utl/charconv.h"
#include "utl/flash_string_view.h"
#include "utl/limits.h"
#include "utl/result.h"
#include "utl/string_view.h"

size_t Print::print(__FlashStringHelper const* text) {
  size_t count{0u};
  if (text != nullptr) {
    for (char const character : utl::flash_string_view{text}) {
      count += write(static_cast<uint8_t>(character));
    }
  }
  return count;
}

size_t Print::print(unsigned int number) {
  // The most digits an unsigned int has.
  static constexpr size_t kDigitsCapacity{utl::numeric_limits<unsigned int>::digits10 + 1u};
  utl::array<char, kDigitsCapacity> digits{};
  // Cannot fail, as the buffer holds the longest an unsigned int is; nothing goes out if it did.
  utl::Result<utl::string_view> const text{utl::to_chars(digits, number)};
  size_t count{0u};

  if (text.IsOk()) {
    for (char const digit : text.value()) {
      count += write(static_cast<uint8_t>(digit));
    }
  }
  return count;
}
