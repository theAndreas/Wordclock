// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The parser of the clock mode command.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_DISPLAY_MSGCMDCLOCKMODEPARSER_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_DISPLAY_MSGCMDCLOCKMODEPARSER_H_

#include "Clock.h"
#include "Communication/error_message.h"
#include "MsgParameterParser.h"
#include "WordclockPlatform.h"
#include "utl/command/command_answer.h"
#include "utl/command/option.h"
#include "utl/status.h"
#include "utl/string_view.h"
#include "utl/utility.h"

/*! \brief The number of options in the parameter table of the clock mode command. */
constexpr size_t kMsgCmdClockModeParserParameterTableSize{2u};

/*!
 * \brief The parser of command 8, the clock mode command: sets the regional way of saying the time,
 *        and whether ES IST stands at every time.
 *
 * Its options:
 * - `-M<mode>`, uint8: sets the regional mode, Clock::ModeType. One from Clock::kNumberOfModes on
 *   is answered with `Error=4:M`, and the mode is left as it was.
 * - `-I<0|1>`, uint8: with any value but 0, ES IST stands at every time; with 0, only at the full
 *   and the half hour.
 *
 * An option the command does not carry is left alone, so `8` alone is a query. Neither option
 * draws anything: DisplayManager draws the new words, as it draws every change of the words.
 *
 * MsgParameterParser reads the options by the parameter table and hands each value to the private
 * `HandleParameter()`, which applies it at once. MsgCmdParser makes the parser and calls Parse(),
 * Process() and SendAnswer() in this order, so an error answered for an option stands in the line
 * before the fields of the answer.
 *
 * The number holds while every overlay is built in; one whose `OVERLAYS_SUPPORT_*` switch is
 * 0 moves the commands behind it down by one.
 */
class MsgCmdClockModeParser
    : public MsgParameterParser<MsgCmdClockModeParser, kMsgCmdClockModeParserParameterTableSize> {
 public:
  /*! \brief A regional mode, as `-M` takes it: Clock::ModeType. */
  using ModeType = Clock::ModeType;

 private:
  friend MsgParameterParser<MsgCmdClockModeParser, kMsgCmdClockModeParserParameterTableSize>;

  static constexpr char kModeOptionShortName{'M'};
  static constexpr char kShowItIsOptionShortName{'I'};

  static constexpr ParameterTableType kParameterTable PROGMEM{
      ParameterTableElementType{kModeOptionShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kShowItIsOptionShortName, utl::OptionType::kUint8}};

  static void HandleParameter(utl::CommandAnswer& answer, char parameter_short_name,
                              uint8_t argument) {
    if (parameter_short_name == kModeOptionShortName) {
      SetMode(answer, static_cast<ModeType>(argument));
    }
    if (parameter_short_name == kShowItIsOptionShortName) {
      Clock::GetInstance().SetShowItIsPermanently(argument != 0u);
    }
  }

  static void SetMode(utl::CommandAnswer& answer, ModeType mode) {
    utl::Status const status{Clock::GetInstance().SetMode(mode)};
    error_message::CheckStatusAndSend(answer, kModeOptionShortName, status,
                                      error_message::ErrorType::kValueOutOfBounds);
  }

  static void Show(utl::CommandAnswer& answer) {
    utl::Status const status{Clock::Show()};
    error_message::CheckStatusAndSend(answer, error_message::ApiType::kClockShow, status,
                                      error_message::ErrorType::kDisplayPending);
  }

 public:
  /*!
   * \brief Makes the parser for `options`.
   *
   * \param[in] options The options of the command, a view into its message, which outlives the
   *                    parser: it reads them in Parse().
   */
  explicit constexpr MsgCmdClockModeParser(utl::string_view options)
      : MsgParameterParser{kParameterTable, options} {}

  /*!
   * \brief Sends the answer: the fields that follow the command number.
   *
   * It sends `M=<mode> I=<0|1>`: the regional mode, and whether ES IST stands at every time.
   * MsgCmdParser ends the line.
   *
   * \param[in,out] answer The answer of the command.
   */
  static void SendAnswer(utl::CommandAnswer& answer) {
    Clock const& clock{Clock::GetInstance()};
    answer.PrintField(kModeOptionShortName, utl::to_underlying(clock.GetMode()));
    answer.PrintField(kShowItIsOptionShortName, uint8_t{clock.GetShowItIsPermanently()});
  }

  /*!
   * \brief Completes the command once Parse() has read its options.
   *
   * It marks the display's buffer to be sent, through Clock::Show(). A refusal would be answered
   * as an error of error_message::ApiType::kClockShow, but no backend refuses.
   *
   * \param[in,out] answer The answer of the command, which takes the refusal.
   */
  static void Process(utl::CommandAnswer& answer) { Show(answer); }
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_DISPLAY_MSGCMDCLOCKMODEPARSER_H_
