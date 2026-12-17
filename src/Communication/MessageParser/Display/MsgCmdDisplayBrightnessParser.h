// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The parser of the display brightness command.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_DISPLAY_MSGCMDDISPLAYBRIGHTNESSPARSER_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_DISPLAY_MSGCMDDISPLAYBRIGHTNESSPARSER_H_

#include "Communication/error_message.h"
#include "Display.h"
#include "MsgParameterParser.h"
#include "WordclockPlatform.h"
#include "utl/command/command_answer.h"
#include "utl/command/option.h"
#include "utl/status.h"
#include "utl/string_view.h"

/*! \brief The number of options in the parameter table of the display brightness command. */
constexpr size_t kMsgCmdDisplayBrightnessParserParameterTableSize{3u};

/*!
 * \brief The parser of command 3, the display brightness command: sets the brightness, and whether
 *        it follows the light sensor and is gamma corrected.
 *
 * Its options:
 * - `-B<brightness>`, uint8: sets the brightness asked for, 0 to 255. What reaches the LEDs is
 *   worked out from it, with the gamma correction, the light sensor and the night switch, and the
 *   current limit can hold it lower.
 * - `-A<0|1>`, uint8: with any value but 0, the brightness follows the light sensor; with 0, it
 *   does not.
 * - `-G<0|1>`, uint8: with any value but 0, the brightness is gamma corrected; with 0, it is not.
 *
 * Each option takes effect at once. An option the command does not carry is left alone, so `3`
 * alone is a query.
 *
 * MsgParameterParser reads the options by the parameter table and hands each value to the private
 * `HandleParameter()`, which applies it at once. MsgCmdParser makes the parser and calls Parse(),
 * Process() and SendAnswer() in this order, so an error answered for an option stands in the line
 * before the fields of the answer.
 */
class MsgCmdDisplayBrightnessParser
    : public MsgParameterParser<MsgCmdDisplayBrightnessParser,
                                kMsgCmdDisplayBrightnessParserParameterTableSize> {
 public:
 private:
  friend MsgParameterParser<MsgCmdDisplayBrightnessParser,
                            kMsgCmdDisplayBrightnessParserParameterTableSize>;
  static constexpr char kBrightnessOptionShortName{'B'};
  static constexpr char kUseAutomaticOptionShortName{'A'};
  static constexpr char kUseGammaCorrectionOptionShortName{'G'};

  static constexpr ParameterTableType kParameterTable PROGMEM{
      ParameterTableElementType{kBrightnessOptionShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kUseAutomaticOptionShortName, utl::OptionType::kUint8},
      ParameterTableElementType{kUseGammaCorrectionOptionShortName, utl::OptionType::kUint8}};

  static void HandleParameter(utl::CommandAnswer& /*answer*/, char parameter_short_name,
                              uint8_t argument) {
    if (parameter_short_name == kBrightnessOptionShortName) {
      Display::GetInstance().SetBrightness(argument);
    }
    if (parameter_short_name == kUseAutomaticOptionShortName) {
      Display::GetInstance().SetBrightnessUseAutomatic(argument != 0u);
    }
    if (parameter_short_name == kUseGammaCorrectionOptionShortName) {
      Display::GetInstance().SetBrightnessUseGammaCorrection(argument != 0u);
    }
  }

  static void Show(utl::CommandAnswer& answer) {
    utl::Status const status{Display::GetInstance().Show()};
    error_message::CheckStatusAndSend(answer, error_message::ApiType::kDisplayShow, status,
                                      error_message::ErrorType::kDisplayPending);
  }

 public:
  /*!
   * \brief Makes the parser for `options`.
   *
   * \param[in] options The options of the command, a view into its message, which outlives the
   *                    parser: it reads them in Parse().
   */
  explicit constexpr MsgCmdDisplayBrightnessParser(utl::string_view options)
      : MsgParameterParser{kParameterTable, options} {}

  /*!
   * \brief Sends the answer: the fields that follow the command number.
   *
   * It sends `B=<brightness> A=<0|1> G=<0|1>`: the brightness asked for, not the one on the
   * LEDs, whether it follows the light sensor, and whether it is gamma corrected. MsgCmdParser
   * ends the line.
   *
   * \param[in,out] answer The answer of the command.
   */
  static void SendAnswer(utl::CommandAnswer& answer) {
    Display const& display{Display::GetInstance()};
    answer.PrintField(kBrightnessOptionShortName, display.GetBrightness());
    answer.PrintField(kUseAutomaticOptionShortName, uint8_t{display.GetBrightnessUseAutomatic()});
    answer.PrintField(kUseGammaCorrectionOptionShortName,
                      uint8_t{display.GetBrightnessUseGammaCorrection()});
  }

  /*!
   * \brief Completes the command once Parse() has read its options.
   *
   * It marks the display's buffer to be sent, through Display::Show(). A refusal would be
   * answered as an error of error_message::ApiType::kDisplayShow, but no backend refuses.
   *
   * \param[in,out] answer The answer of the command, which takes the refusal.
   */
  static void Process(utl::CommandAnswer& answer) { Show(answer); }
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_DISPLAY_MSGCMDDISPLAYBRIGHTNESSPARSER_H_
