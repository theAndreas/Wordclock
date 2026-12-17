// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The conversions between strings and numbers that the command parsers use.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_STRING_TOOLS_H_
#define WORDCLOCK_SRC_COMMUNICATION_STRING_TOOLS_H_

#include <stddef.h>
#include <stdint.h>

#include "utl/charconv.h"
#include "utl/limits.h"
#include "utl/span.h"
#include "utl/string_view.h"

/*!
 * \brief The conversions between strings and numbers that the command parsers use, and a copy of a
 *        string into a buffer of a given size and an append to one.
 */
namespace string_tools {

/*! \brief What a conversion by StringTo() found. */
enum class ResultType : uint8_t {
  kOverflow, /*!< A number out of range; the value is left as it was. */
  kNoValue,  /*!< No number at the start of the string; the value is left as it was. */
  kOk        /*!< A number, stored in the value. */
};

constexpr size_t npos{static_cast<size_t>(-1)}; /*!< The largest `size_t`, for no position. */
constexpr char kNullCharacter{'\0'};            /*!< The character that ends a string. */
using PositionType = uint8_t;                   /*!< A position in a string, counted from 0. */
using LengthType = uint8_t;                     /*!< A length of a string, in characters. */

/*! \brief What the conversions are built from, not part of the interface. */
namespace internal {

/*!
 * \brief Returns the position of `end` in `string`.
 *
 * A position is a byte because what is read here is one line of a command, which is far shorter
 * than 256 characters; a longer string would have its position cut short here.
 *
 * \param[in] string The start of the string.
 * \param[in] end A pointer into the string, at or behind `string`.
 * \return The number of characters from `string` to `end`.
 */
constexpr PositionType ToPosition(char const* string, char const* end) {
  return static_cast<PositionType>(end - string);
}

/*!
 * \brief Returns what utl::from_chars() read, as a ResultType, and sets `position` to its end.
 *
 * \param[in] string The start of the string read.
 * \param[in] read What utl::from_chars() gave.
 * \param[out] position The number of characters to the end it gave.
 * \return ResultType::kOk, ResultType::kOverflow for a number out of range, or ResultType::kNoValue
 *         where no number begins.
 */
ResultType ToResultType(char const* string, utl::from_chars_result const& read,
                        PositionType& position);

/*!
 * \brief Returns `result` of an unsigned type, but a minus before digits as a number out of range.
 *
 * utl::from_chars() refuses the minus as no number, as the standard does; here it is one below the
 * type, as `-1` into a `uint8_t` is, since the parser would otherwise read the minus as the next
 * option. Its end is behind the digits that follow it.
 *
 * \param[in] string The start of the string read, terminated.
 * \param[in] result What ToResultType() gave for it.
 * \param[in] base The base read in, 2 to 36.
 * \param[in,out] position The number of characters read, set behind the digits for a minus.
 * \return `result`, or ResultType::kOverflow for a minus before digits.
 */
ResultType ToUnsignedResult(char const* string, ResultType result, uint8_t base,
                            PositionType& position);

}  // namespace internal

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

/*!
 * \brief Converts the number at the start of `string` into the integer `value`, in the base `base`.
 *
 * The number is read by utl::from_chars(), as std::from_chars() reads it: the digits of `base`,
 * behind a minus for a signed type, and nothing else; no white space, no plus. It ends at the
 * first character that is not one of its digits.
 *
 * A number beyond the range of the type of `value`, or one with a minus for an unsigned type,
 * comes back as ResultType::kOverflow, with `value` left as it was and `position` behind its
 * digits: `-1` into a `uint8_t` is out of range rather than missing.
 *
 * \param[in] string The string, with the number at its start, terminated.
 * \param[out] position The number of characters read, the minus included, or 0 if there is no
 *                      number.
 * \param[out] value The number, of an integer type.
 * \param[in] base The base, 2 to 36.
 * \return ResultType::kOk if the number was stored in `value`, ResultType::kOverflow as above, or
 *         ResultType::kNoValue if `string` does not start with a number; `value` is left as it was
 *         but for ResultType::kOk.
 */
template <typename Integer>
ResultType StringTo(char const* string, PositionType& position, Integer& value,
                    uint8_t base = 10u) {
  utl::string_view const text{string};
  ResultType const result{internal::ToResultType(
      string, utl::from_chars(text.begin(), text.end(), value, base), position)};
  return utl::numeric_limits<Integer>::is_signed
             ? result
             : internal::ToUnsignedResult(string, result, base, position);
}

/*!
 * \brief Converts the number at the start of `string` into the floating-point `value`.
 *
 * The number is read by utl::from_chars(), as the integers are: a minus, digits with a point
 * before, among or behind them, and an exponent, `e` with a sign and digits; no white space, no
 * plus, no `inf`, `nan` or hexadecimal. The fourth parameter is not used: it is there so that a
 * call with a base compiles for every type of `value`.
 *
 * A number beyond the range of a float, or too close to zero for one, comes back as
 * ResultType::kOverflow, with `value` left as it was and `position` behind the number, its
 * exponent included.
 *
 * \param[in] string The string, with the number at its start, terminated.
 * \param[out] position The number of characters read, or 0 if there is no number.
 * \param[out] value The number.
 * \return ResultType::kOk if the number was stored in `value`, ResultType::kOverflow as above, or
 *         ResultType::kNoValue if `string` does not start with a number; `value` is left as it was
 *         but for ResultType::kOk.
 */
ResultType StringTo(char const* string, PositionType& position, float& value, uint8_t = 10u);

}  // namespace string_tools

#endif  // WORDCLOCK_SRC_COMMUNICATION_STRING_TOOLS_H_
