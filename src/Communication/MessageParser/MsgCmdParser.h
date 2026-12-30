// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The commands by number, and the parser that hands a message to the one it names.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_MSGCMDPARSER_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_MSGCMDPARSER_H_

#include <stddef.h>
#include <stdint.h>

#include "Communication/error_message.h"
#include "Message.h"
#include "Overlays.h"
#include "utl/reference_wrapper.h"
#include "utl/utility.h"

/*!
 * \brief The parser of a whole message: tells the command apart by its number and hands the rest of
 *        the message to that command's parser.
 *
 * Communication makes one for each complete message and calls Parse(), which also sends the
 * answer.
 */
class MsgCmdParser {
 public:
  /*!
   * \brief The commands, by the number that a message starts with.
   *
   * The numbers count up from 0 in this order. The four overlay commands exist only while
   * their overlay is built in, by OVERLAYS_SUPPORT_DATE, OVERLAYS_SUPPORT_TEMPERATURE,
   * OVERLAYS_SUPPORT_TEXT and OVERLAYS_SUPPORT_SHOWPIECE, and the commands behind one that is not
   * move down by one. message_catalog takes its command numbers from here.
   */
  enum class CommandType : uint8_t {
    kNone,                /*!< No command: what a message becomes that names none. */
    kRemoteProcedureCall, /*!< A remote procedure call, MsgCmdRemoteProcedureCallParser. */
    kDisplayColor,        /*!< The colour of the display, MsgCmdDisplayColorParser. */
    kDisplayBrightness,   /*!< The brightness of the display, MsgCmdDisplayBrightnessParser. */
    kDisplayPixel,        /*!< One pixel of the display, MsgCmdDisplayPixelParser. */
#if OVERLAYS_SUPPORT_DATE
    kOverlayDate, /*!< The date overlay, MsgCmdOverlayDateParser. */
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
    kOverlayTemperature, /*!< The temperature overlay, MsgCmdOverlayTemperatureParser. */
#endif
#if OVERLAYS_SUPPORT_TEXT
    kOverlayText, /*!< The text overlay, MsgCmdOverlayTextParser. */
#endif
    kClockMode,   /*!< The wording of the time, MsgCmdClockModeParser. */
    kAnimation,   /*!< The animation of a word change, MsgCmdAnimationParser. */
    kTime,        /*!< The time of the clock, MsgCmdTimeParser. */
    kDate,        /*!< The date of the clock, MsgCmdDateParser. */
    kStatus,      /*!< The readings of the clock, which it only answers, MsgCmdStatusParser. */
    kNetwork,     /*!< The network the clock joins, MsgCmdNetworkParser. */
    kNightSwitch, /*!< When the clock dims or goes dark at night, MsgCmdNightSwitchParser. */
    kColorCycle,  /*!< The cycle of the colour round the wheel, MsgCmdColorCycleParser. */
    kConsole,     /*!< The password of the clock's pages, MsgCmdConsoleParser. */
#if OVERLAYS_SUPPORT_SHOWPIECE
    /*
     * Behind the others rather than beside the overlays above: the numbers are what a front end
     * and anybody's notes have written down, and one put in between would move those behind it.
     */
    kOverlayShowpiece, /*!< The showpiece overlay, MsgCmdOverlayShowpieceParser. */
#endif
    kNumberOfCommands /*!< The number of commands, kNone among them; not a command. */
  };

 private:
  utl::reference_wrapper<Message const> incoming_message_;

 public:
  /*!
   * \brief Makes a parser for `message`.
   *
   * \param[in] message The message, without its end-of-message character. The parser keeps a
   *                    reference to it, not a copy.
   */
  explicit constexpr MsgCmdParser(Message const& message) : incoming_message_{message} {}

  /*!
   * \brief Reads the command number of the message, runs the command's parser on the rest, and ends
   *        the answer line.
   *
   * The command number and the options are read by utl::ReadCommand(): the number is the run of
   * decimal digits that the message starts with, leading zeros allowed, and what follows the
   * digits up to the first space is not read, so `9x` is command 9. A message that does not start
   * with a digit, the number 0, and a number past the last command, however many digits it has,
   * are CommandType::kNone. The options are the message from its first space on; a message
   * without a space has none: `9-A3` is command 9 without an option, as `9` is.
   *
   * A command is answered with its number. Then its parser is made from the options and run through
   * MsgParameterParser::Parse(), `Process()` and `SendAnswer()`, in this order: the errors of the
   * options come first, as they are read, and the fields of the answer behind them, as in `12
   * Error=3:V V=...`, each part apart by a space. CommandType::kNone is answered with `Error=2`,
   * error_message::ErrorType::kWrongCommand, and no number. Either way console::PrintLine() ends
   * the line.
   */
  void Parse();
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_MSGCMDPARSER_H_
