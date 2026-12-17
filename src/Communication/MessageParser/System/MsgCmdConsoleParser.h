// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Sets the password the web console asks for, or takes it away.
 *
 * One option in, one answer out, and they are not the same field. The password goes in and is never
 * read back, exactly as the WiFi pass phrase is not - what comes back is whether one is set at all,
 * which is the only thing somebody needs to know from the outside.
 *
 * Sent with an empty password, `16 -P`, the command clears it so that the console answers
 * everybody again. That is the way back for a clock whose password was forgotten, and it is why
 * this command is worth having on the serial line rather than only in the console it locks: the
 * console would ask for the very password that is missing.
 *
 * `16` on its own asks and changes nothing, as every other command without options does. It used
 * to clear as well, which made the shorthand a trap: the panel asks for every command it knows by
 * its bare number when its socket opens, so opening the panel took the password off the clock.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_SYSTEM_MSGCMDCONSOLEPARSER_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_SYSTEM_MSGCMDCONSOLEPARSER_H_

#include <stddef.h>

#include "Communication/string_tools.h"
#include "MsgParameterParser.h"
#include "System.h"
#include "WordclockPlatform.h"
#include "utl/array.h"
#include "utl/command/command_answer.h"
#include "utl/command/option.h"
#include "utl/null_character.h"
#include "utl/string_view.h"

/*! \brief The number of options in the parameter table of the console command. */
constexpr size_t kMsgCmdConsoleParserParameterTableSize{1u};

/*!
 * \brief The parser of command 16, the console command: sets the password the web console asks for.
 *
 * Its option:
 * - `-P<password>`, string: the password, up to the next option, without trailing spaces, and cut
 *   to what System::kPasswordStringLength holds. An empty one, `16 -P`, clears it.
 *
 * Process() stores it through System::SetConsolePassword() when `-P` was given, and does nothing
 * without it, so `16` alone is a query. It is stored on the ESP32 and the RP2350; the AVR and the
 * simulator refuse it, and keep no password. A refusal is not answered.
 *
 * The answer says whether a password is set, never which one.
 *
 * MsgParameterParser reads the options by the parameter table and hands each value to the private
 * `HandleParameter()`, which keeps it for Process(). MsgCmdParser makes the parser and calls
 * Parse(), Process() and SendAnswer() in this order, so an error answered for an option stands in
 * the line before the fields of the answer.
 *
 * The number holds while every overlay is built in; one whose `OVERLAYS_SUPPORT_*` switch is
 * 0 moves the commands behind it down by one.
 */
class MsgCmdConsoleParser
    : public MsgParameterParser<MsgCmdConsoleParser, kMsgCmdConsoleParserParameterTableSize> {
 private:
  friend MsgParameterParser<MsgCmdConsoleParser, kMsgCmdConsoleParserParameterTableSize>;

  static constexpr char kPasswordShortName{'P'};
  static constexpr char kProtectedShortName{'A'};

  static constexpr ParameterTableType kParameterTable PROGMEM{
      ParameterTableElementType{kPasswordShortName, utl::OptionType::kText}};

  utl::array<char, System::kPasswordStringLength> password_{};
  /*
   * Whether -P was given at all, which is not the same question as whether the password is
   * empty: `16 -P` clears the password on purpose, and `16` alone must leave it alone. Without
   * this the two cannot be told apart, and the bare number cleared - see the \file block.
   */
  bool password_given_{false};

  /*
   * Copied by its length, as the text is a view into the message, not terminated there:
   * 16 -Psecret -A1 stores "secret". One too long for its buffer is cut to what fits.
   */
  void HandleParameter(utl::CommandAnswer& /*answer*/, char parameter_short_name,
                       utl::string_view argument) {
    if (parameter_short_name == kPasswordShortName) {
      string_tools::StringCopy(password_, argument);
      password_given_ = true;
    }
  }

 public:
  /*!
   * \brief Makes the parser for `options`.
   *
   * \param[in] options The options of the command, a view into its message, which outlives the
   *                    parser: it reads them in Parse().
   */
  explicit constexpr MsgCmdConsoleParser(utl::string_view options)
      : MsgParameterParser{kParameterTable, options} {}

  /*!
   * \brief Sends the answer: the fields that follow the command number.
   *
   * It sends `A=<0|1>`: whether a password is set, and never which one. MsgCmdParser ends the
   * line.
   *
   * \param[in,out] answer The answer of the command.
   */
  static void SendAnswer(utl::CommandAnswer& answer) {
    answer.PrintField(kProtectedShortName, uint8_t{System::GetInstance().IsConsoleProtected()});
  }

  /*!
   * \brief Completes the command once Parse() has read its options.
   *
   * It stores the password of `-P`, the empty one of `16 -P` included, which clears it. Without
   * `-P` nothing is stored, so `16` alone only asks.
   */
  void Process(utl::CommandAnswer& /*answer*/) const {
    if (password_given_) {
      System::GetInstance().SetConsolePassword(password_.data());
    }
  }
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_SYSTEM_MSGCMDCONSOLEPARSER_H_
