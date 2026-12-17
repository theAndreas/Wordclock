// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The error answer, printed into the answer of a command.
 */

#include "Communication/error_message.h"

#include "WordclockPlatform.h"
#include "utl/command/command_answer.h"
#include "utl/status.h"
#include "utl/utility.h"

namespace error_message {
namespace {

// The code of `error` as the answer sends it.
uint8_t CodeOf(ErrorType error) { return utl::to_underlying(error); }

}  // namespace

void Send(utl::CommandAnswer& answer, ErrorType error) { answer.PrintError(CodeOf(error)); }

void Send(utl::CommandAnswer& answer, char option_short_name, ErrorType error) {
  answer.PrintError(CodeOf(error), option_short_name);
}

void Send(utl::CommandAnswer& answer, MsgParameter parameter, ErrorType error) {
  Send(answer, parameter.GetOptionShortName(), error);
}

void Send(utl::CommandAnswer& answer, utl::Status const& status) {
  Send(answer, status.IsOk() ? ErrorType::kNoError : ErrorType::kUnknown);
}

void CheckStatusAndSend(utl::CommandAnswer& answer, ApiType api, utl::Status const& status,
                        ErrorType error) {
  if (!status.IsOk()) {
    // F() keeps the text in flash on the AVR; the ESP32's and the RP2350's cores define it as a
    // cast.
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    answer.PrintError(utl::ErrorSource{F("Api"), utl::to_underlying(api)}, CodeOf(error));
  }
}

void CheckStatusAndSend(utl::CommandAnswer& answer, char option_short_name,
                        utl::Status const& status, ErrorType error) {
  if (!status.IsOk()) {
    Send(answer, option_short_name, error);
  }
}

}  // namespace error_message
