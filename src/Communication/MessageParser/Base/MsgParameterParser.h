// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The base of the command parsers, which reads the options by a parameter table.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_BASE_MSGPARAMETERPARSER_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_BASE_MSGPARAMETERPARSER_H_

#include <stddef.h>

#include <type_traits>

#include "Communication/MessageParser/Base/msg_parameter_reader.h"
#include "Communication/string_tools.h"
#include "MsgParameter.h"
#include "WordclockPlatform.h"
#include "utl/all_any_of.h"
#include "utl/array.h"
#include "utl/flash_span.h"
#include "utl/reference_wrapper.h"

/*!
 * \brief The base of the command parsers: has msg_parameter_reader::Parse() read the options of a
 *        command by its parameter table, and hands each value to the derived parser.
 *
 * How an option is written, and how one that cannot be read is answered, is described at
 * msg_parameter_reader.
 *
 * Each command parser derives from this class with itself as `Derived`, makes this class its
 * friend, hands its table and the parameter string to the constructor, and provides a hook for
 * each kind of option its table names, which is not virtual. The overlay parsers share one
 * `Derived`, MsgCmdOverlayParser, which provides the hooks for them.
 * - `HandleParameter(char, T)` takes the short name and the value of each number that was read
 *   without error, `T` being the type its table entry names.
 * - `HandleParameter(char, const char*, LengthType)` takes the short name of each string, a
 *   pointer to its first character and its length; see msg_parameter_reader::Parse().
 *
 * A parser also offers a public constructor that takes the parameter string, `Process()`, which
 * carries out what the options asked for, and `SendAnswer()`, which sends the fields of the
 * answer, mostly through SendAnswerParameter(). MsgCmdParser makes the parser and calls Parse(),
 * `Process()` and `SendAnswer()`, in this order.
 *
 * \tparam Derived The command parser that derives from this class.
 * \tparam ParameterTableSize The number of options in the parameter table.
 */
template <typename Derived, size_t ParameterTableSize>
class MsgParameterParser {
 public:
  /*! \brief Not copied: a parser is made for one message, where it is used. */
  MsgParameterParser(MsgParameterParser const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  MsgParameterParser& operator=(MsgParameterParser const&) = delete;

  /*! \brief An entry of the parameter table: one option, with the type of its argument. */
  using ParameterTableElementType = MsgParameter;
  /*! \brief The parameter table: one entry for each option of the command. */
  using ParameterTableType = utl::array<ParameterTableElementType, ParameterTableSize>;
  /*! \brief A position in the parameter string, string_tools::PositionType. */
  using PositionType = string_tools::PositionType;
  /*! \brief The length handed on with a string argument, string_tools::LengthType. */
  using LengthType = string_tools::LengthType;

 protected:
  /*! \brief The character between the short name and the value of an answer field, `=`. */
  static constexpr char kOptionArgumentDelimiter{'='};

  /*!
   * \brief Makes a parser that reads `parameter` by `parameter_table`.
   *
   * The parser keeps a pointer to the parameter string and a reference to the table, not
   * copies; both have to outlive it. On the AVR it reads each entry of the table out of flash
   * through utl::flash_span, so the table has to be declared PROGMEM there.
   *
   * \param[in] parameter_table The parameter table of the command.
   * \param[in] parameter The parameter string, terminated by a null character.
   */
  // NOLINTNEXTLINE(bugprone-crtp-constructor-accessibility)
  constexpr MsgParameterParser(ParameterTableType const& parameter_table, char const* parameter)
      : parameter_buffer_{parameter}, parameter_table_{parameter_table} {
    /*
     * Protected rather than private with the derived class as a friend, which is what
     * clang-tidy asks for: a friend would open this base's whole private side to it, where
     * protected opens only what is meant for it. What the private constructor would
     * prevent - somebody inheriting this template with another class's Derived - the
     * assertion catches instead, at the first point where Derived is a complete type.
     */
    static_assert(
        std::is_base_of_v<MsgParameterParser, Derived>,
        "MsgParameterParser is a CRTP base: Derived has to be the class that inherits it");
  }

  /*! \brief Destroys the parser. */
  ~MsgParameterParser() = default;

 private:
  using ArgumentType = msg_parameter_reader::Argument;
  using ArgumentTypeType = MsgParameter::ArgumentTypeType;

  char const* parameter_buffer_{nullptr};
  utl::reference_wrapper<ParameterTableType const> parameter_table_;

  Derived& Underlying() { return static_cast<Derived&>(*this); }

  static constexpr bool IsArgumentTypeDeclared(ArgumentTypeType argument_type) {
    return utl::any_of(Derived::kParameterTable.begin(), Derived::kParameterTable.end(),
                       [argument_type](ParameterTableElementType const& element) {
                         return element.GetArgumentType() == argument_type;
                       });
  }

  /*
   * Compiled only for a type the parser's table names, so a parser declares the hooks of its own
   * options and no others. The call of a type the table does not name would go to whatever
   * HandleParameter() the parser has - a uint16_t into one taking a byte - converted without a
   * word; that was what would have cut -I300 to 44 the day the pixel index became a uint16_t
   * without a hook for one. Left out, a narrowing in the calls that remain is a -Wconversion
   * error rather than a quiet truncation.
   */
  template <ArgumentTypeType Type, typename T>
  void HandleNumber(ArgumentType const& argument, T ArgumentType::* member) {
    if constexpr (IsArgumentTypeDeclared(Type)) {
      if (argument.parameter.GetArgumentType() == Type) {
        Underlying().HandleParameter(argument.parameter.GetOptionShortName(), argument.*member);
      }
    }
  }

  // Every type, whether switched on or not: msg_parameter_reader hands on none it does not read.
  void HandleArgument(ArgumentType const& argument) {
    HandleNumber<ArgumentTypeType::kChar>(argument, &ArgumentType::char_value);
    HandleNumber<ArgumentTypeType::kUint8>(argument, &ArgumentType::uint8_value);
    HandleNumber<ArgumentTypeType::kUint16>(argument, &ArgumentType::uint16_value);
    HandleNumber<ArgumentTypeType::kUint32>(argument, &ArgumentType::uint32_value);
    HandleNumber<ArgumentTypeType::kUint64>(argument, &ArgumentType::uint64_value);
    HandleNumber<ArgumentTypeType::kInt8>(argument, &ArgumentType::int8_value);
    HandleNumber<ArgumentTypeType::kInt16>(argument, &ArgumentType::int16_value);
    HandleNumber<ArgumentTypeType::kInt32>(argument, &ArgumentType::int32_value);
    HandleNumber<ArgumentTypeType::kInt64>(argument, &ArgumentType::int64_value);
    HandleNumber<ArgumentTypeType::kFloat>(argument, &ArgumentType::float_value);
    HandleNumber<ArgumentTypeType::kDouble>(argument, &ArgumentType::double_value);
    if constexpr (IsArgumentTypeDeclared(ArgumentTypeType::kString)) {
      if (argument.parameter.GetArgumentType() == ArgumentTypeType::kString) {
        Underlying().HandleParameter(argument.parameter.GetOptionShortName(), argument.string_value,
                                     argument.length);
      }
    }
  }

 public:
  /*! \brief Returns the parameter string the parser reads. */
  [[nodiscard]] char const* GetParameter() const { return parameter_buffer_; }
  /*! \brief Returns the parameter table the parser reads the options by. */
  [[nodiscard]] ParameterTableType const& GetParameterTable() const {
    return parameter_table_.get();
  }

  /*!
   * \brief Reads the options of the parameter string, answers those it cannot read, and hands the
   *        others to the derived parser's `HandleParameter()`.
   *
   * What is read, and in which order, is described at msg_parameter_reader::Parse().
   */
  void Parse() {
    msg_parameter_reader::Parse(parameter_buffer_,
                                utl::flash_span<ParameterTableElementType>{parameter_table_.get()},
                                [this](ArgumentType const& argument) { HandleArgument(argument); });
  }

  /*!
   * \brief Sends one field of the answer, such as `A=3`, with a space behind it.
   *
   * It writes the short name, `=` and `value` to `Serial`, and prints `value` as Serial.print()
   * prints its type.
   *
   * \tparam T The type of the value.
   * \param[in] option_short_name The short name of the option the field answers.
   * \param[in] value The value.
   * \param[in] append_space False to leave out the space, for the last field before the line ends.
   */
  template <typename T>
  static void SendAnswerParameter(char option_short_name, T value, bool append_space = true) {
    Serial.print(option_short_name);
    Serial.print(kOptionArgumentDelimiter);
    Serial.print(value);
    if (append_space) {
      Serial.print(' ');
    }
  }
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_BASE_MSGPARAMETERPARSER_H_
