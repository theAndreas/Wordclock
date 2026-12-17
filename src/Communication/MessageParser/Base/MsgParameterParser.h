// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The base of the command parsers, which reads the options by a parameter table.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_BASE_MSGPARAMETERPARSER_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_BASE_MSGPARAMETERPARSER_H_

#include <stddef.h>
#include <stdint.h>

#include "utl/all_any_of.h"
#include "utl/array.h"
#include "utl/command/command_answer.h"
#include "utl/command/option.h"
#include "utl/command/read_options.h"
#include "utl/flash_span.h"
#include "utl/reference_wrapper.h"
#include "utl/string_view.h"
#include "utl/type_traits.h"

/*!
 * \brief The base of the command parsers: has utl::ReadOptions() read the options of a command by
 *        its parameter table, and hands each value to the derived parser.
 *
 * How an option is written, and how one that cannot be read is answered, is described at
 * utl::ReadOptions(). Of the types of utl::OptionType, the commands take utl::OptionType::kUint8,
 * kUint16 and kText, the three Utl always reads.
 *
 * Each command parser derives from this class with itself as `Derived`, makes this class its
 * friend, hands its table and its options to the constructor, and provides a hook for each type
 * of option its table names, which is not virtual. The overlay parsers share one `Derived`,
 * MsgCmdOverlayParser, which provides the hooks for them.
 * - `HandleParameter(utl::CommandAnswer&, char, T)` takes the short name and the value of each
 *   number that was read without error, `T` being `uint8_t` or `uint16_t`, as its table entry
 *   names.
 * - `HandleParameter(utl::CommandAnswer&, char, utl::string_view)` takes the short name and the
 *   text of each utl::OptionType::kText, a view into the message.
 *
 * Each takes the command's answer first, for an error of a value it cannot take, which stands in
 * the line where its option was read; a hook that refuses none leaves it unnamed.
 *
 * A parser also offers a public constructor that takes the options, `Process()`, which carries
 * out what the options asked for, and `SendAnswer()`, which prints the fields of the answer.
 * MsgCmdParser makes the parser and calls Parse(), `Process()` and `SendAnswer()`, in this order,
 * each with the command's utl::CommandAnswer.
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
  using ParameterTableElementType = utl::Option;
  /*! \brief The parameter table: one entry for each option of the command. */
  using ParameterTableType = utl::array<ParameterTableElementType, ParameterTableSize>;

 protected:
  /*!
   * \brief Makes a parser that reads `options` by `parameter_table`.
   *
   * The parser keeps the view of the options and a reference to the table, not copies; both have
   * to outlive it. utl::ReadOptions() reads each entry of the table through utl::flash_span, so
   * the table has to be declared PROGMEM on the AVR.
   *
   * \param[in] parameter_table The parameter table of the command.
   * \param[in] options The options of the command, as utl::ReadCommand() finds them in its message.
   */
  // NOLINTNEXTLINE(bugprone-crtp-constructor-accessibility)
  constexpr MsgParameterParser(ParameterTableType const& parameter_table, utl::string_view options)
      : options_{options}, parameter_table_{parameter_table} {
    /*
     * Protected rather than private with the derived class as a friend, which is what
     * clang-tidy asks for: a friend would open this base's whole private side to it, where
     * protected opens only what is meant for it. What the private constructor would
     * prevent - somebody inheriting this template with another class's Derived - the
     * assertion catches instead, at the first point where Derived is a complete type.
     */
    static_assert(
        utl::is_base_of<MsgParameterParser, Derived>::value,
        "MsgParameterParser is a CRTP base: Derived has to be the class that inherits it");
  }

  /*! \brief Destroys the parser. */
  ~MsgParameterParser() = default;

 private:
  utl::string_view options_;
  utl::reference_wrapper<ParameterTableType const> parameter_table_;

  Derived& Underlying() { return static_cast<Derived&>(*this); }

  static constexpr bool IsOptionTypeDeclared(utl::OptionType option_type) {
    return utl::any_of(Derived::kParameterTable.begin(), Derived::kParameterTable.end(),
                       [option_type](ParameterTableElementType const& element) {
                         return element.type == option_type;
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
  template <utl::OptionType Type, typename T>
  void HandleValue(utl::OptionArgument const& option, utl::CommandAnswer& answer) {
    if constexpr (IsOptionTypeDeclared(Type)) {
      if (T const* const value{option.value.template get_if<T>()}) {
        Underlying().HandleParameter(answer, option.name, *value);
      }
    }
  }

  void HandleOption(utl::OptionArgument const& option, utl::CommandAnswer& answer) {
    HandleValue<utl::OptionType::kUint8, uint8_t>(option, answer);
    HandleValue<utl::OptionType::kUint16, uint16_t>(option, answer);
    HandleValue<utl::OptionType::kText, utl::string_view>(option, answer);
  }

 public:
  /*!
   * \brief Reads the options, answers those it cannot read, and hands the others to the derived
   *        parser's `HandleParameter()`.
   *
   * What is read, and in which order, is described at utl::ReadOptions().
   *
   * \param[in,out] answer The answer of the command, which takes the errors.
   */
  void Parse(utl::CommandAnswer& answer) {
    utl::ReadOptions(
        options_, utl::flash_span<ParameterTableElementType>{parameter_table_.get()},
        [this, &answer](utl::OptionArgument const& option) { HandleOption(option, answer); },
        answer);
  }
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_BASE_MSGPARAMETERPARSER_H_
