// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The reading of a command's options by its parameter table, once for every command parser.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_BASE_MSG_PARAMETER_READER_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_BASE_MSG_PARAMETER_READER_H_

#include <stdint.h>

#include "Communication/string_tools.h"
#include "MsgParameter.h"
#include "utl/flash_span.h"
#include "utl/function_ref.h"

// The configuration: what a build chooses, which CLAUDE.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kChar. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_CHAR 0
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kUint8. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_UINT8 1
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kUint16. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_UINT16 1
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kUint32. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_UINT32 0
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kUint64. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_UINT64 0
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kInt8. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_INT8 0
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kInt16. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_INT16 0
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kInt32. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_INT32 0
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kInt64. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_INT64 0
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kFloat. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_FLOAT 0
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kDouble. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_DOUBLE 0
/*! \brief 1 reads the arguments of type MsgParameter::ArgumentTypeType::kString. */
#define MSG_PARAMETER_PARSER_ARGUMENT_TYPE_STRING 1
// NOLINTEND(cppcoreguidelines-macro-usage)

/*!
 * \brief Reads the options of a command by its parameter table, answers those it cannot read and
 *        hands the others on, one at a time.
 *
 * A command arrives as `9 -A3 -M1`, and MsgCmdParser hands the parser of command 9 the rest of the
 * message from its first space on, ` -A3 -M1`: the parameter string. An option is a `-`, its short
 * name, one character, and its argument right behind the short name. The entry of the short name
 * in the parameter table says the type of the argument, and with it how the argument is read:
 * - A number is read in base 10 by string_tools::StringTo(): its digits, behind a minus for a
 *   signed type, and no space or plus in front. It ends at the first character that is not part
 *   of it; what follows it up to the next `-` is skipped.
 * - A string runs up to the next `-` or the end of the parameter string, so it cannot hold a `-`.
 *   It keeps the spaces before and behind it, the one before the next option included.
 *
 * Whatever stands outside an option is skipped without an answer. Which argument types are read
 * at all is decided when the firmware is built, by the MSG_PARAMETER_PARSER_ARGUMENT_TYPE_
 * switches: as delivered, ArgumentTypeType::kUint8, kUint16 and kString. An option of another
 * type is skipped without an answer, as one of ArgumentTypeType::kNone is.
 *
 * An option that cannot be read is answered right away, in the middle of the answer line, with
 * the code of the error and the short name of the option, as in `Error=4:A`:
 * - `Error=3`, error_message::ErrorType::kParameterUnknown: the table has no entry for the short
 *   name.
 * - `Error=5`, error_message::ErrorType::kNoValueGiven: a number without a digit, or with a space
 *   or a plus in front, such as `-A 3` or `-A+3`.
 * - `Error=4`, error_message::ErrorType::kValueOutOfBounds: a number outside the range of its type,
 *   such as `-A256` or `-A-1` for a `uint8_t`.
 *
 * Such an option is not handed on, so the setting it was to change is left as it was; the options
 * behind it are still read.
 *
 * The command parsers do not call it themselves: MsgParameterParser does, and hands each option
 * to the parser's `HandleParameter()`.
 */
namespace msg_parameter_reader {

// A position in the parameter string, and the length handed on with a string argument.
using string_tools::LengthType;
using string_tools::PositionType;

/*!
 * \brief An option that was read: its entry of the parameter table and its argument, in the member
 *        of the union its argument type names.
 */
struct Argument {
  MsgParameter parameter; /*!< The entry of the option in the parameter table. */
  /*
   * A union rather than utl::variant: the entry above already says which member holds the
   * argument, and a variant would keep a second index beside it. All of them, not only those
   * switched on, so that MsgParameterParser can name each without a switch around it. The
   * widest starts at 0 for cppcoreguidelines-pro-type-member-init, which cannot see that a member
   * is written before it is read; that costs the AVR 6 bytes of flash.
   */
  union {
    char char_value;           /*!< The argument of ArgumentTypeType::kChar. */
    uint8_t uint8_value;       /*!< The argument of ArgumentTypeType::kUint8. */
    uint16_t uint16_value;     /*!< The argument of ArgumentTypeType::kUint16. */
    uint32_t uint32_value;     /*!< The argument of ArgumentTypeType::kUint32. */
    uint64_t uint64_value{0u}; /*!< The argument of ArgumentTypeType::kUint64. */
    int8_t int8_value;         /*!< The argument of ArgumentTypeType::kInt8. */
    int16_t int16_value;       /*!< The argument of ArgumentTypeType::kInt16. */
    int32_t int32_value;       /*!< The argument of ArgumentTypeType::kInt32. */
    int64_t int64_value;       /*!< The argument of ArgumentTypeType::kInt64. */
    float float_value;         /*!< The argument of ArgumentTypeType::kFloat. */
    double double_value;       /*!< The argument of ArgumentTypeType::kDouble. */
    char const* string_value;  /*!< The argument of ArgumentTypeType::kString; see Parse(). */
  };
  LengthType length{0u}; /*!< The length of `string_value`; see Parse(). */
};

/*! \brief What takes each option that was read without error. */
using HandlerType = utl::function_ref<void(Argument const&)>;

/*!
 * \brief Reads the options of `parameter` by `parameter_table`, answers those it cannot read, and
 *        hands the others to `handler`, in the order they stand in.
 *
 * It reads the string from its start to its null character. A string is handed on with a pointer
 * to its first character in the parameter string, where it is not terminated, and its number of
 * characters plus one: the size of a buffer that holds it with a null character, as
 * string_tools::StringCopy() takes it. An empty string, as `-T` has in `-T-A1`, is handed on with
 * the length 1.
 *
 * After a number without a digit or an empty string, the reading goes on at the first
 * character of the argument: `-A -M1` answers `Error=5:A` and still reads `-M1`. A string is
 * handed on even with a leading or trailing space; it is for the handler to trim it.
 *
 * An option at the very end of the parameter string has an empty argument and is read as
 * any other: `9 -A` answers `Error=5:A`, and `13 -S -P` hands on two empty strings. An
 * unknown short name is answered with `Error=3`, and the reading goes on at the character
 * behind it: `9 -X-A3` answers `Error=3:X` and reads `-A3`.
 *
 * \param[in] parameter The parameter string, terminated by a null character.
 * \param[in] parameter_table The parameter table of the command, which lies in flash on the AVR.
 * \param[in] handler What takes each option that was read.
 */
void Parse(char const* parameter, utl::flash_span<MsgParameter> parameter_table,
           HandlerType handler);

}  // namespace msg_parameter_reader

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_BASE_MSG_PARAMETER_READER_H_
