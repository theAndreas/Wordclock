// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The conversions between strings and numbers that the command parsers use.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_STRING_TOOLS_H_
#define WORDCLOCK_SRC_COMMUNICATION_STRING_TOOLS_H_

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include <limits>
#include <type_traits>

#include "utl/charconv.h"
#include "utl/result.h"
#include "utl/string_view.h"

/*!
 * \brief The conversions between strings and numbers that the command parsers use, and a copy of a
 *        string into a buffer of a given size and an append to one.
 */
namespace string_tools {

/*! \brief What a conversion by StringTo() found. */
enum class ResultType {
  kOverflow, /*!< A number out of range; what the value is then depends on its type. */
  kNoValue,  /*!< No number at the start of the string; the value is left as it was. */
  kOk        /*!< A number, stored in the value. */
};

constexpr size_t npos{static_cast<size_t>(-1)}; /*!< The largest `size_t`, for no position. */
constexpr char kNullCharacter{'\0'};            /*!< The character that ends a string. */
using PositionType = uint8_t;                   /*!< A position in a string, counted from 0. */
using LengthType = uint8_t;                     /*!< A length of a string, in characters. */

/*! \brief What the conversions are built from, not part of the interface. */
namespace internal {

constexpr uint8_t kDecimalDigits{10u}; /*!< The digits of base 10, where the letters start. */
constexpr uint8_t kNoDigit{36u};       /*!< The value of a character that is no digit. */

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
 * \brief Returns the value of a digit of any base up to 36.
 *
 * \param[in] character The character.
 * \return Its value, or kNoDigit for a character that is no digit.
 */
constexpr uint8_t ToDigitValue(char character) {
  if ((character >= '0') && (character <= '9')) {
    return static_cast<uint8_t>(character - '0');
  }
  if ((character >= 'a') && (character <= 'z')) {
    return static_cast<uint8_t>(character - 'a' + kDecimalDigits);
  }
  if ((character >= 'A') && (character <= 'Z')) {
    return static_cast<uint8_t>(character - 'A' + kDecimalDigits);
  }
  return kNoDigit;
}

/*!
 * \brief Returns whether `character` is a digit of `base`.
 *
 * \param[in] character The character.
 * \param[in] base The base, 2 to 36.
 * \return True if its value lies below `base`.
 */
constexpr bool IsDigit(char character, uint8_t base) { return ToDigitValue(character) < base; }

/*!
 * \brief Returns the end of a number, a minus and the digits of `base` that follow it.
 *
 * \param[in] string The start of the number.
 * \param[in] last The end of the string.
 * \param[in] base The base, 2 to 36.
 * \return Behind the digits, or `string` when no digit follows.
 */
char const* SkipNumber(char const* string, char const* last, uint8_t base);

}  // namespace internal

/*!
 * \brief Copies at most `length` - 1 characters of `source` into `destination`, and terminates it.
 *
 * A shorter `source` is followed by terminators up to `length` - 1, as strncpy() writes them. The
 * terminator at `length` - 1 is written whatever `source` holds.
 *
 * \param[out] destination The buffer, with room for `length` characters.
 * \param[in] source The string to copy, terminated.
 * \param[in] length The size of `destination`, its terminator included. At 0 there is no room even
 *                   for the terminator, and `destination` is left as it was.
 */
void StringCopy(char* destination, char const* source, size_t length);

/*!
 * \brief Appends `text` behind the string in `destination`, as much of it as fits, and terminates
 *        it.
 *
 * \param[in,out] destination The buffer, with room for `length` characters.
 * \param[in] text The characters to append.
 * \param[in] length The size of `destination`, its terminator included.
 * \return Whether all of `text` fit. If it did not, `destination` holds as much as did, so a chain
 *         of appends joined by && stops at the first that is cut. False, with nothing written, if
 *         `destination` holds no terminator within `length` characters, which at 0 it cannot.
 */
bool StringAppend(char* destination, utl::string_view text, size_t length);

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
template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>>* = nullptr>
ResultType StringTo(char const* string, PositionType& position, Integer& value,
                    uint8_t base = 10u) {
  char const* const last{string + utl::string_view{string}.size()};
  utl::Result<char const*> const end{utl::from_chars(string, last, value, base)};
  if (end.IsOk()) {
    position = internal::ToPosition(string, end.value());
    return ResultType::kOk;
  }
  /*
   * from_chars() gives no end with an error, as std::from_chars() does for a number out of
   * range; the parser needs it to go on behind the digits rather than read them as the next
   * option. A minus for an unsigned type is refused as no number, which here is one too big.
   */
  char const* const number_end{internal::SkipNumber(string, last, base)};
  position = internal::ToPosition(string, number_end);
  return (number_end == string) ? ResultType::kNoValue : ResultType::kOverflow;
}

/*!
 * \brief Converts the number at the start of `string` into the floating-point `value`.
 *
 * The number is read by strtod(), which skips leading white space and takes a sign. The
 * fourth parameter is not used: it is there so that a call with a base compiles for every
 * type of `value`.
 *
 * A number beyond the range of the type of `value` comes back as ResultType::kOverflow, with
 * `value` set to the largest or the most negative finite value of the type, by its sign;
 * `inf` counts as such a number. One too close to zero for strtod() comes back as
 * ResultType::kOverflow as well, with `value` set to 0.
 *
 * \param[in] string The string, with the number at its start.
 * \param[out] position The number of characters read, white space and sign included, or 0 if there
 *                      is no number.
 * \param[out] value The number, of a floating-point type.
 * \return ResultType::kOk if the number was stored in `value`, ResultType::kOverflow as above, or
 *         ResultType::kNoValue if `string` does not start with a number; `value` is then left as it
 *         was.
 */
template <typename Float, std::enable_if_t<std::is_floating_point_v<Float>>* = nullptr>
ResultType StringTo(char const* string, PositionType& position, Float& value, uint8_t = 10u) {
  char* end{nullptr};
  errno = 0;
  // Utl parses no floating point, and `string` is terminated, as every message is.
  double const value_big{strtod(string, &end)};  // NOLINT(bugprone-unsafe-functions)
  position = internal::ToPosition(string, end);

  if (string == end) {
    return ResultType::kNoValue;
  }
  if (value_big > static_cast<double>(std::numeric_limits<Float>::max())) {
    value = std::numeric_limits<Float>::max();
    return ResultType::kOverflow;
  }
  if (value_big < static_cast<double>(std::numeric_limits<Float>::lowest())) {
    value = std::numeric_limits<Float>::lowest();
    return ResultType::kOverflow;
  }
  if (errno == ERANGE) {
    // Within the range, so what strtod() reports is an underflow.
    value = 0;
    return ResultType::kOverflow;
  }
  value = static_cast<Float>(value_big);
  return ResultType::kOk;
}

}  // namespace string_tools

#endif  // WORDCLOCK_SRC_COMMUNICATION_STRING_TOOLS_H_
