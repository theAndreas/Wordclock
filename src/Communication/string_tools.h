// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The copy of a string into a buffer of a given size, and the append to one.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_STRING_TOOLS_H_
#define WORDCLOCK_SRC_COMMUNICATION_STRING_TOOLS_H_

#include <stddef.h>
#include <stdint.h>

#include "utl/span.h"
#include "utl/string_view.h"

/*! \brief The copy of a string into a buffer of a given size, and the append to one. */
namespace string_tools {

constexpr char kNullCharacter{'\0'}; /*!< The character that ends a string. */
using LengthType = uint8_t;          /*!< A length of a string, in characters. */

/*!
 * \brief Copies as much of `source` into `destination` as fits beside a terminator, and terminates
 *        it.
 *
 * It copies up to the terminator of `source`, as strncpy() does, and follows a shorter `source`
 * with terminators up to the end of `destination`. The terminator in its last character is written
 * whatever `source` holds, and `source` is read no further than the character before it.
 *
 * \param[out] destination The buffer, its terminator included. An empty one has no room even for
 *                         the terminator, and is left as it is.
 * \param[in] source The string to copy, terminated.
 */
void StringCopy(utl::span<char> destination, char const* source);

/*!
 * \brief Copies as much of `text` into `destination` as fits beside a terminator, and terminates
 *        it.
 *
 * It copies the characters of the view and no further, so a view into a line, which holds no
 * terminator at its end, is copied without what follows it there. The rest of `destination` is
 * cleared, as the other StringCopy() clears it.
 *
 * \param[out] destination The buffer, its terminator included. An empty one has no room even for
 *                         the terminator, and is left as it is.
 * \param[in] text The characters to copy.
 */
void StringCopy(utl::span<char> destination, utl::string_view text);

/*!
 * \brief Appends `text` behind the string in `destination`, as much of it as fits, and terminates
 *        it.
 *
 * \param[in,out] destination The buffer, its terminator included.
 * \param[in] text The characters to append.
 * \return Whether all of `text` fit. If it did not, `destination` holds as much as did, so a chain
 *         of appends joined by && stops at the first that is cut. False, with nothing written, if
 *         `destination` holds no terminator, which an empty one cannot.
 */
bool StringAppend(utl::span<char> destination, utl::string_view text);

}  // namespace string_tools

#endif  // WORDCLOCK_SRC_COMMUNICATION_STRING_TOOLS_H_
