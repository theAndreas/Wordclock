// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The conversions between strings and numbers that the command parsers use.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_STRINGTOOLS_H_
#define WORDCLOCK_SRC_COMMUNICATION_STRINGTOOLS_H_

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <limits>
#include <type_traits>

#include "utl/charconv.h"
#include "utl/result.h"

/*!
 * \brief The conversions between strings and numbers that the command parsers use, and a copy of a
 *        string into a buffer of a given size.
 *
 * Every function is static; the object holds nothing.
 */
class StringTools {
 public:
  /*! \brief What a conversion by StringTo() found. */
  enum class ResultType {
    kOverflow, /*!< A number out of range; what the value is then depends on its type. */
    kNoValue,  /*!< No number at the start of the string; the value is left as it was. */
    kOk        /*!< A number, stored in the value. */
  };
  /*
   * struct ResultType {
   *    PositionType Position;
   *    ConvertResultType ConvertResult;
   * }
   *
   * enum ConvertResultType {
   *    CONVERT_RESULT_OVERFLOW,
   *    CONVERT_RESULT_NO_VALUE,
   *    CONVERT_RESULT_OK
   * };
   */

  static constexpr size_t npos{
      static_cast<size_t>(-1)};               /*!< The largest `size_t`, for no position. */
  static constexpr char kNullCharacter{'\0'}; /*!< The character that ends a string. */
  using PositionType = uint8_t;               /*!< A position in a string, counted from 0. */
  using LengthType = uint8_t;                 /*!< A length of a string, in characters. */

 private:
  static constexpr uint8_t kDecimalDigits{10u};
  static constexpr uint8_t kNoDigit{36u};

  // A position is a byte because what is read here is one line of a command, which is far
  // shorter than 256 characters; a longer string would have its position cut short here.
  static PositionType ToPosition(char const* string, char const* end) {
    return static_cast<PositionType>(end - string);
  }

  static constexpr bool IsDigit(char character, uint8_t base) {
    return ToDigitValue(character) < base;
  }

  // The value of a digit of any base up to 36, and 36 for a character that is none.
  static constexpr uint8_t ToDigitValue(char character) {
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

  // Behind a minus and the digits of `base` that follow it, or `string` when no digit does.
  static char const* SkipNumber(char const* string, char const* last, uint8_t base) {
    char const* digits{string};
    if ((digits != last) && (*digits == '-')) {
      digits++;
    }
    char const* end{digits};
    while ((end != last) && IsDigit(*end, base)) {
      end++;
    }
    return (end == digits) ? string : end;
  }

 public:
  /*! \brief Makes the string tools, which hold nothing. */
  constexpr StringTools() {}
  /*! \brief Destroys the string tools. */
  ~StringTools() = default;

  /*!
   * \brief Copies at most `length` - 1 characters of `source` into `destination`, and terminates
   *        it.
   *
   * The copy is done by strncpy(), so a shorter `source` is followed by terminators up to
   * `length` - 1. The terminator at `length` - 1 is written whatever `source` holds.
   *
   * \param[out] destination The buffer, with room for `length` characters.
   * \param[in] source The string to copy, terminated.
   * \param[in] length The size of `destination`, its terminator included. At 0 there is no room
   *                   even for the terminator, and `destination` is left as it was.
   */
  static void StringCopy(char* destination, char const* source, size_t length) {
    if (length == 0u) {
      return;
    }
    strncpy(destination, source, length - 1u);
    destination[length - 1u] = kNullCharacter;
  }

  /*!
   * \brief Converts the number at the start of `string` into the integer `value`, in the base
   *        `base`.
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
   *         ResultType::kNoValue if `string` does not start with a number; `value` is left as it
   *         was but for ResultType::kOk.
   */
  template <typename Integer, std::enable_if_t<std::is_integral_v<Integer>>* = nullptr>
  static ResultType StringTo(char const* string, PositionType& position, Integer& value,
                             uint8_t base = 10u) {
    char const* const last{string + strlen(string)};
    utl::Result<char const*> const end{utl::from_chars(string, last, value, base)};
    if (end.IsOk()) {
      position = ToPosition(string, end.value());
      return ResultType::kOk;
    }
    /*
     * from_chars() gives no end with an error, as std::from_chars() does for a number out of
     * range; the parser needs it to go on behind the digits rather than read them as the next
     * option. A minus for an unsigned type is refused as no number, which here is one too big.
     */
    char const* const number_end{SkipNumber(string, last, base)};
    position = ToPosition(string, number_end);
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
   * \param[out] position The number of characters read, white space and sign included, or 0 if
   *                      there is no number.
   * \param[out] value The number, of a floating-point type.
   * \return ResultType::kOk if the number was stored in `value`, ResultType::kOverflow as above, or
   *         ResultType::kNoValue if `string` does not start with a number; `value` is then left as
   *         it was.
   */
  template <typename Float, std::enable_if_t<std::is_floating_point_v<Float>>* = nullptr>
  static ResultType StringTo(char const* string, PositionType& position, Float& value,
                             uint8_t = 10u) {
    char* end = nullptr;
    errno = 0;
    double value_big = strtod(string, &end);
    position = ToPosition(string, end);

    if (string == end) {
      return ResultType::kNoValue;
    } else if (value_big > static_cast<double>(std::numeric_limits<Float>::max())) {
      value = std::numeric_limits<Float>::max();
      return ResultType::kOverflow;
    } else if (value_big < static_cast<double>(std::numeric_limits<Float>::lowest())) {
      value = std::numeric_limits<Float>::lowest();
      return ResultType::kOverflow;
    } else if (errno == ERANGE) {
      // Within the range, so what strtod() reports is an underflow.
      value = 0;
      return ResultType::kOverflow;
    } else {
      value = static_cast<Float>(value_big);
      return ResultType::kOk;
    }
  }
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_STRINGTOOLS_H_
