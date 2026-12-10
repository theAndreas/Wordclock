// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The console: where the commands arrive and their answers go, bound by each backend.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_CONSOLE_H_
#define WORDCLOCK_SRC_COMMUNICATION_CONSOLE_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/optional.h"

/*!
 * \brief The console, which the firmware reads its commands from and prints its answers to.
 *
 * Declared here and defined by each backend, beside the port it binds: the AVR's USART, the
 * simulator's window, the serial port and the web socket on the ESP32 and the RP2350. The binding
 * is the linker's, so a call costs what a call to the port does, and nothing is virtual.
 *
 * A second console, as a Bluetooth transport would be, is the backend's to add: it reads the
 * sources one after the other and prints to every one, as the ESP32's and the RP2350's do with the
 * serial port and the web socket.
 */
namespace console {

/*!
 * \brief Takes the next character that arrived.
 *
 * \return The character, or nullopt when none waits.
 */
utl::optional<char> Read();

/*!
 * \brief Prints one character.
 *
 * \param[in] character The character.
 */
void Print(char character);

/*!
 * \brief Prints a text.
 *
 * \param[in] text The text, terminated.
 */
void Print(char const* text);

/*!
 * \brief Prints a text kept in flash.
 *
 * \param[in] text The text, F("...") or a PROGMEM array.
 */
void Print(__FlashStringHelper const* text);

/*!
 * \brief Prints a number, in decimal.
 *
 * This and the next are the widest an answer holds. On the AVR a `uint16_t` is an `unsigned int`,
 * which an `int` there does not hold; a `uint32_t` matches neither, and does not compile rather
 * than print cut short.
 *
 * \param[in] number The number.
 */
void Print(int number);

/*!
 * \copydoc Print(int)
 */
void Print(uint16_t number);

/*!
 * \brief Ends the line.
 */
void PrintLine();

}  // namespace console

#endif  // WORDCLOCK_SRC_COMMUNICATION_CONSOLE_H_
