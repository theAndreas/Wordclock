// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The reading of a command's options, once for every command parser.
 *
 * \internal
 * It used to be a part of MsgParameterParser, a template of the command parser, and so was
 * compiled once for each command: some 2.6 KiB of the AVR's flash and 3 KiB on the RP2350 and the
 * ESP32 went to copies of the same loop. Here it is compiled once, and hands each option back
 * through a utl::function_ref, which MsgParameterParser binds to the parser. That is one call more
 * on the way to a hook, which made the AVR's deepest stack 36 bytes deeper.
 */

#include "Communication/MessageParser/Base/msg_parameter_reader.h"

#include "Communication.h"
#include "Communication/error_message.h"
#include "utl/command/command_answer.h"
#include "utl/null_character.h"
#include "utl/reference_wrapper.h"

namespace msg_parameter_reader {
namespace {

using ArgumentTypeType = MsgParameter::ArgumentTypeType;

constexpr char kOptionStartChar{'-'};
constexpr uint8_t kArgumentNumberBase{10u};

bool IsEndOfStringReached(char character) {
  return (character == utl::kNullCharacter) ||
         ((character == Communication::GetEndOfMessageChar()) || (character == kOptionStartChar));
}

void HandleConvertResult(utl::CommandAnswer& answer, MsgParameter parameter,
                         string_tools::ResultType result) {
  if (result == string_tools::ResultType::kNoValue) {
    error_message::Send(answer, parameter, error_message::ErrorType::kNoValueGiven);
  }
  if (result == string_tools::ResultType::kOverflow) {
    error_message::Send(answer, parameter, error_message::ErrorType::kValueOutOfBounds);
  }
}

// One reading of a parameter string, so that what every step needs is not handed down each.
class Reader {
 public:
  Reader(char const* parameter, utl::flash_span<MsgParameter> parameter_table, HandlerType handler,
         utl::CommandAnswer& answer)
      : parameter_{parameter},
        parameter_table_{parameter_table},
        handler_{handler},
        answer_{answer} {}

  void Parse() {
    StateType state{StateType::kParse};
    char option_short_name{utl::kNullCharacter};
    PositionType position{0u};

    while (true) {
      char const current_char{GetCharacter(position)};

      /*
       * The argument starts here, at the end of the string as well, where it is empty. The
       * loop used to stop at the null character before it got here, and an option that
       * ended the line was dropped: 13 -S -P forgot no network and 16 -P cleared no
       * password.
       */
      if (state == StateType::kOptionArgument) {
        position += ParseOption(option_short_name, position);
        state = StateType::kParse;
        continue;
      }
      if (current_char == utl::kNullCharacter) {
        break;
      }

      if (state == StateType::kParse) {
        if (current_char == kOptionStartChar) {
          state = StateType::kOptionChar;
        }
      } else {
        option_short_name = current_char;
        state = StateType::kOptionArgument;
      }
      position++;
    }
  }

 private:
  enum class StateType : uint8_t { kParse, kOptionChar, kOptionArgument };

  char const* parameter_;
  utl::flash_span<MsgParameter> parameter_table_;
  HandlerType handler_;
  utl::reference_wrapper<utl::CommandAnswer> answer_;

  /*
   * The parameter string is read by position up to its terminator, through these two alone. A
   * view of it would need its length first and a bound on every read.
   */
  // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  [[nodiscard]] char GetCharacter(PositionType position) const { return parameter_[position]; }
  [[nodiscard]] char const* GetArgument(PositionType position) const {
    return &parameter_[position];
  }
  // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)

  // Finds the entry of `option_short_name`; false, with `parameter` left as it was, for a short
  // name the table does not hold.
  bool FindParameter(char option_short_name, MsgParameter& parameter) const {
    for (MsgParameter const element : parameter_table_) {
      if (element.GetOptionShortName() == option_short_name) {
        parameter = element;
        return true;
      }
    }
    return false;
  }

  /*
   * Reads the argument of `option_short_name` at `position` and hands it on, and says how many
   * characters it read. None for an unknown short name, so that the character behind it is read
   * again as anything else is: it used to be skipped, even when it began the next option.
   */
  PositionType ParseOption(char option_short_name, PositionType position) {
    MsgParameter parameter;

    if (FindParameter(option_short_name, parameter)) {
      return ParseArgument(parameter, GetArgument(position));
    }
    error_message::Send(answer_.get(), option_short_name,
                        error_message::ErrorType::kParameterUnknown);
    return 0u;
  }

  // Long, as one branch per type of argument is, each behind the switch that builds it in.
  // NOLINTNEXTLINE(readability-function-size)
  PositionType ParseArgument(MsgParameter parameter, char const* argument) {
    ArgumentTypeType const argument_type{parameter.GetArgumentType()};
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_CHAR
    if (argument_type == ArgumentTypeType::kChar) {
      return ConvertArgument<char>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_UINT8
    if (argument_type == ArgumentTypeType::kUint8) {
      return ConvertArgument<uint8_t>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_UINT16
    if (argument_type == ArgumentTypeType::kUint16) {
      return ConvertArgument<uint16_t>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_UINT32
    if (argument_type == ArgumentTypeType::kUint32) {
      return ConvertArgument<uint32_t>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_UINT64
    if (argument_type == ArgumentTypeType::kUint64) {
      return ConvertArgument<uint64_t>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_INT8
    if (argument_type == ArgumentTypeType::kInt8) {
      return ConvertArgument<int8_t>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_INT16
    if (argument_type == ArgumentTypeType::kInt16) {
      return ConvertArgument<int16_t>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_INT32
    if (argument_type == ArgumentTypeType::kInt32) {
      return ConvertArgument<int32_t>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_INT64
    if (argument_type == ArgumentTypeType::kInt64) {
      return ConvertArgument<int64_t>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_FLOAT
    if (argument_type == ArgumentTypeType::kFloat) {
      return ConvertArgument<float>(parameter, argument);
    }
#endif
#if MSG_PARAMETER_PARSER_ARGUMENT_TYPE_STRING
    if (argument_type == ArgumentTypeType::kString) {
      return ConvertArgumentToString(parameter, argument);
    }
#endif
    return 0u;
  }

  // The number goes into the argument's alternative of `T`, and is handed on only where StringTo()
  // answers kOk, which has written it then.
  template <typename T>
  PositionType ConvertArgument(MsgParameter parameter, char const* argument) {
    Argument read;
    read.parameter = parameter;
    PositionType position{0u};
    string_tools::ResultType const result{string_tools::StringTo(
        argument, position, read.value.template emplace<T>(), kArgumentNumberBase)};
    HandleConvertResult(answer_.get(), parameter, result);
    if (result == string_tools::ResultType::kOk) {
      handler_(read);
    }
    return position;
  }

  PositionType ConvertArgumentToString(MsgParameter parameter, char const* argument) {
    PositionType position{0u};
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic): as GetCharacter() above
    while (!IsEndOfStringReached(argument[position])) {
      position++;
    }
    Argument read;
    read.parameter = parameter;
    read.value = StringArgument{argument, static_cast<LengthType>(position + 1u)};
    handler_(read);
    return position;
  }
};

}  // namespace

void Parse(char const* parameter, utl::flash_span<MsgParameter> parameter_table,
           HandlerType handler, utl::CommandAnswer& answer) {
  Reader{parameter, parameter_table, handler, answer}.Parse();
}

}  // namespace msg_parameter_reader
