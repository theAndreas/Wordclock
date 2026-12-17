// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Where text is printed to, as Arduino's Print: the part of it that Utl prints through.
 */

#ifndef WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_PRINT_H_
#define WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_PRINT_H_

#include <stddef.h>
#include <stdint.h>

#include "arduino/Progmem.h"

/*!
 * \brief Where text is printed to, as Arduino's Print: the part of it that Utl prints through.
 *
 * Utl's Error and Status print themselves to a Print, and their sources are compiled into the
 * simulator whether the firmware prints one or not. SerialShim is not one: the firmware prints
 * through Serial's own functions, as on the AVR.
 *
 * A class that derives from it is `final`: the destructor is protected and not virtual, as no
 * Print is deleted through one, which -Wnon-virtual-dtor accepts of a final class alone. And
 * UTL_CHECK_ACCESS stays off, as Utl then reports a misuse on Serial, which is no Print here.
 */
class Print {
 public:
  /*! \brief Not copied: what derives from it is the one serial port. */
  Print(Print const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Print& operator=(Print const&) = delete;

  /*!
   * \brief Writes one byte.
   *
   * \param[in] value The byte.
   * \return The number of bytes written, 1 or 0.
   */
  virtual size_t write(uint8_t value) = 0;  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Prints a text in flash, up to its terminating null character.
   *
   * \param[in] text The text, F("...") or a PROGMEM array; nullptr prints nothing.
   * \return The number of bytes written.
   */
  size_t print(__FlashStringHelper const* text);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Prints one character.
   *
   * \param[in] character The character.
   * \return The number of bytes written, 1 or 0.
   */
  size_t print(char character) {  // NOLINT(readability-identifier-naming)
    return write(static_cast<uint8_t>(character));
  }

  /*!
   * \brief Prints `number` in decimal.
   *
   * \param[in] number The number.
   * \return The number of bytes written.
   */
  size_t print(unsigned int number);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Ends the line: a carriage return and a line feed.
   *
   * \return The number of bytes written.
   */
  size_t println() {  // NOLINT(readability-identifier-naming)
    size_t const count{write(static_cast<uint8_t>('\r'))};
    return count + write(static_cast<uint8_t>('\n'));
  }

 protected:
  Print() = default;
  ~Print() = default;
};

#endif  // WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_PRINT_H_
