// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief How a line of the serial port becomes a command.
 */

#include "Communication.h"

#include "Communication/console.h"
#include "MsgCmdParser.h"
#include "utl/command/command_answer.h"
#include "utl/optional.h"

void Communication::Task() {
  if (IsMessageComplete()) {
    /*
     * A line that did not fit is refused whole, with one error. It used to be answered with
     * an error per character dropped and then run cut short: 7 -T and fifty letters set the
     * overlay text to its first forty-five.
     */
    if (is_message_too_long_) {
      // Outside the command parser's line framing, so it is a line of its own, ended as
      // MsgCmdParser ends its lines.
      utl::CommandAnswer answer{console::Print};
      error_message::Send(answer, error_message::ErrorType::kMessageTooLong);
      console::PrintLine();
    } else {
      MsgCmdParser cmd_parser{incoming_message_};
      cmd_parser.Parse();
    }
    incoming_message_.Clear();
    is_message_too_long_ = false;
    state_ = StateType::kMessageIncomplete;
  } else {
    AddMessagePart();
  }
}

void Communication::AddMessagePart() {
  while (utl::optional<char> const read{console::Read()}) {
    char const in_char{*read};
    // The end-of-message marker terminates the message but is not part of
    // it, so stop before appending it to the buffer.
    if (in_char == kEndOfMessageChar) {
      state_ = StateType::kMessageComplete;
      break;
    }
    if (!incoming_message_.AddChar(in_char).IsOk()) {
      is_message_too_long_ = true;
    }
  }
}
