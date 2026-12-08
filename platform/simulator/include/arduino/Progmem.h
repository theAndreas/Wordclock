// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The Arduino flash-memory accessors, as plain memory access for the simulator.
 *
 * On the simulator everything lives in normal RAM, so the flash accessors collapse to plain memory
 * access. They are functions of avr-libc's signatures rather than macros: Utl reads its tables
 * through them by address, `void const*`, as it does on the AVR, and a macro that dereferenced its
 * argument would read the element of whatever type that address was given as.
 */

#ifndef WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_PROGMEM_H_
#define WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_PROGMEM_H_

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/*!
 * \brief Puts a variable into flash, as Arduino's PROGMEM; here it is empty, and the variable stays
 *        in RAM.
 */
#define PROGMEM

/*! \brief A pointer to a text in flash, as avr-libc's PGM_P. */
#define PGM_P const char*

/*!
 * \brief The type of a string in flash, as Arduino's.
 *
 * Only declared, never defined: it exists so that a flash string and a RAM string are different
 * types and pick different print() overloads, as they do on every target.
 */
class __FlashStringHelper;  // NOLINT(bugprone-reserved-identifier): the Arduino core's name

/*!
 * \brief Keeps a string literal in flash, as Arduino's F(); here the literal stays where it is.
 *
 * The result is a `const __FlashStringHelper*`, as on Arduino, which SerialShim::print() and
 * Print::print() take.
 *
 * \param[in] x The string literal.
 */
// A macro as Arduino's F() is, which the core calls by that name.
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define F(x) (reinterpret_cast<const __FlashStringHelper*>(x))

// NOLINTBEGIN(readability-identifier-naming): avr-libc's names, by which the firmware and Utl
// call them on every target.

/*!
 * \brief Reads the byte at `address` in flash, as avr-libc's pgm_read_byte().
 *
 * \param[in] address The address of the byte.
 * \return The byte.
 */
inline uint8_t pgm_read_byte(void const* address) { return *static_cast<uint8_t const*>(address); }

/*
 * What avr-libc does in flash, done here in RAM by the C functions it mirrors: a stand-in that
 * reached for anything else would be a second implementation to keep in step. The callers are
 * where the check's exception is decided, as Font.h decides it.
 */
// NOLINTBEGIN(bugprone-unsafe-functions)

/*!
 * \brief Reads the 16 bits at `address` in flash, as avr-libc's pgm_read_word().
 *
 * \param[in] address The address of the word.
 * \return The word.
 */
inline uint16_t pgm_read_word(void const* address) {
  uint16_t value{0u};
  memcpy(&value, address, sizeof(value));
  return value;
}

/*!
 * \brief Reads the 32 bits at `address` in flash, as avr-libc's pgm_read_dword().
 *
 * \param[in] address The address of the double word.
 * \return The double word.
 */
inline uint32_t pgm_read_dword(void const* address) {
  uint32_t value{0u};
  memcpy(&value, address, sizeof(value));
  return value;
}

/*!
 * \brief Reads the pointer at `address` in flash, as avr-libc's pgm_read_ptr().
 *
 * \param[in] address The address of the pointer.
 * \return The pointer.
 */
inline void const* pgm_read_ptr(void const* address) {
  return *static_cast<void const* const*>(address);
}

/*!
 * \brief Copies `count` bytes from `flash` to `ram`, as avr-libc's memcpy_P().
 *
 * \param[out] ram Where the bytes go.
 * \param[in] flash Where the bytes come from.
 * \param[in] count The number of bytes.
 * \return `ram`.
 */
inline void* memcpy_P(void* ram, void const* flash, size_t count) {
  return memcpy(ram, flash, count);
}

/*!
 * \brief Compares `count` bytes of `ram` with those of `flash`, as avr-libc's memcmp_P().
 *
 * \param[in] ram The bytes in RAM.
 * \param[in] flash The bytes in flash.
 * \param[in] count The number of bytes.
 * \return 0 if they are equal, else the difference of the first that differ.
 */
inline int memcmp_P(void const* ram, void const* flash, size_t count) {
  return memcmp(ram, flash, count);
}

/*!
 * \brief Returns the length of the text in flash, as avr-libc's strlen_P().
 *
 * \param[in] flash The text, terminated.
 * \return The number of characters before the terminating null character.
 */
inline size_t strlen_P(char const* flash) { return strlen(flash); }

// NOLINTEND(bugprone-unsafe-functions)

// NOLINTEND(readability-identifier-naming)

#endif  // WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_ARDUINO_PROGMEM_H_
