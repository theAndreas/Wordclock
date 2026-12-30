// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The parser of the showpiece overlay command.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_OVERLAY_MSGCMDOVERLAYSHOWPIECEPARSER_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_OVERLAY_MSGCMDOVERLAYSHOWPIECEPARSER_H_

#include <stdint.h>

#include "Communication/error_message.h"
#include "MsgParameterParser.h"
#include "Overlays.h"
#include "Showpiece.h"
#include "WordclockPlatform.h"
#include "utl/command/command_answer.h"
#include "utl/command/option.h"
#include "utl/string_view.h"
#include "utl/utility.h"

/*! \brief The number of options in the parameter table of MsgCmdOverlayShowpieceParser. */
constexpr size_t kMsgCmdOverlayShowpieceParserParameterTableSize{9u};

/*!
 * \brief The parser of command 17, the showpiece overlay command: sets what it shows, when, how
 *        long and how fast.
 *
 * Its options:
 * - `-H<hour>`, uint8: sets the hour it starts in. One above 23 is answered with `Error=4:H`.
 * - `-N<minute>`, uint8: sets the minute it starts in. One above 59 is answered with `Error=4:N`.
 * - `-M<month>` and `-D<day>`, uint8: limit it to a month and to a day of the month, 0 lifting the
 *   limit. Neither is checked.
 * - `-V<days>`, uint8: sets on how many days after the date of `-M` and `-D` it starts as well, 0
 *   for the date only. It is not checked.
 * - `-E<endurance>`, uint8: sets the seconds it shows for. 0 is answered with `Error=4:E`.
 * - `-S<speed>`, uint8: sets the speed of the piece, from 1 the slowest to 255 the fastest; at 0 it
 *   stands.
 * - `-K<kind>`, uint8: sets the piece it shows, a Showpiece::PieceType: 0 the fireworks, 1 the
 *   rainbow, 2 the heartbeat. Any other is answered with `Error=4:K`.
 * - `-A<0|1>`, uint8: switches the overlay on with any value but 0, and off with 0.
 *
 * An option that is refused leaves its setting as it was. An option the command does not carry is
 * left alone, so a command without options is a query. The letters the other overlay commands
 * share mean the same here; the minute is `-N`, as the night switch has it, since `-M` is the
 * month, and the piece is `-K`, since `-P` is their period.
 *
 * MsgCmdParser takes the command only while OVERLAYS_SUPPORT_SHOWPIECE is 1.
 */
class MsgCmdOverlayShowpieceParser
    : public MsgParameterParser<MsgCmdOverlayShowpieceParser,
                                kMsgCmdOverlayShowpieceParserParameterTableSize> {
 private:
  friend MsgParameterParser<MsgCmdOverlayShowpieceParser,
                            kMsgCmdOverlayShowpieceParserParameterTableSize>;

  static constexpr char kHourShortName{'H'};
  static constexpr char kMinuteShortName{'N'};
  static constexpr char kMonthShortName{'M'};
  static constexpr char kDayShortName{'D'};
  static constexpr char kValidShortName{'V'};
  static constexpr char kEnduranceShortName{'E'};
  static constexpr char kSpeedShortName{'S'};
  static constexpr char kPieceShortName{'K'};
  static constexpr char kActiveShortName{'A'};

  static constexpr ParameterTableType kParameterTable PROGMEM{
      ParameterTableElementType{kHourShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kMinuteShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kMonthShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kDayShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kValidShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kEnduranceShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kSpeedShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kPieceShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kActiveShortName, utl::OptionType::kUint8}};

  static void HandleParameter(utl::CommandAnswer& answer, char parameter_short_name,
                              uint8_t argument) {
    Overlays& overlays{Overlays::GetInstance()};

    if (parameter_short_name == kHourShortName) {
      CheckStatus(answer, parameter_short_name, overlays.SetShowpieceHour(argument));
    }
    if (parameter_short_name == kMinuteShortName) {
      CheckStatus(answer, parameter_short_name, overlays.SetShowpieceMinute(argument));
    }
    if (parameter_short_name == kMonthShortName) {
      overlays.SetShowpieceMonth(argument);
    }
    if (parameter_short_name == kDayShortName) {
      overlays.SetShowpieceDay(argument);
    }
    if (parameter_short_name == kValidShortName) {
      overlays.SetShowpieceValidInDays(argument);
    }
    if (parameter_short_name == kEnduranceShortName) {
      CheckStatus(answer, parameter_short_name, overlays.SetShowpieceEnduranceInSeconds(argument));
    }
    if (parameter_short_name == kSpeedShortName) {
      overlays.SetShowpieceSpeed(argument);
    }
    if (parameter_short_name == kPieceShortName) {
      CheckStatus(answer, parameter_short_name,
                  overlays.SetShowpiecePiece(static_cast<Showpiece::PieceType>(argument)));
    }
    if (parameter_short_name == kActiveShortName) {
      overlays.SetShowpieceIsActive(argument != 0u);
    }
  }

  static void CheckStatus(utl::CommandAnswer& answer, char parameter_short_name,
                          utl::Status status) {
    error_message::CheckStatusAndSend(answer, parameter_short_name, status,
                                      error_message::ErrorType::kValueOutOfBounds);
  }

 public:
  /*!
   * \brief Makes the parser for `options`.
   *
   * \param[in] options The options of the command, a view into its message, which outlives the
   *                    parser: it reads them in Parse().
   */
  explicit constexpr MsgCmdOverlayShowpieceParser(utl::string_view options)
      : MsgParameterParser{kParameterTable, options} {}

  /*!
   * \brief Sends the answer: the fields that follow the command number.
   *
   * It sends `H=<hour> N=<minute> M=<month> D=<day> V=<days> E=<endurance> S=<speed> K=<kind>
   * A=<0|1>`, the settings of the overlay once the options are applied. MsgCmdParser ends the line.
   *
   * \param[in,out] answer The answer of the command.
   */
  static void SendAnswer(utl::CommandAnswer& answer) {
    Overlays const& overlays{Overlays::GetInstance()};

    answer.PrintField(kHourShortName, overlays.GetShowpieceHour());
    answer.PrintField(kMinuteShortName, overlays.GetShowpieceMinute());
    answer.PrintField(kMonthShortName, overlays.GetShowpieceMonth());
    answer.PrintField(kDayShortName, overlays.GetShowpieceDay());
    answer.PrintField(kValidShortName, overlays.GetShowpieceValidInDays());
    answer.PrintField(kEnduranceShortName, overlays.GetShowpieceEnduranceInSeconds());
    answer.PrintField(kSpeedShortName, overlays.GetShowpieceSpeed());
    answer.PrintField(kPieceShortName, utl::to_underlying(overlays.GetShowpiecePiece()));
    answer.PrintField(kActiveShortName, uint8_t{overlays.GetShowpieceIsActive()});
  }

  /*!
   * \brief Completes the command once Parse() has read its options.
   *
   * Nothing is left to do: every option is applied as Parse() reads it.
   */
  static void Process(utl::CommandAnswer& /*answer*/) {}
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_OVERLAY_MSGCMDOVERLAYSHOWPIECEPARSER_H_
