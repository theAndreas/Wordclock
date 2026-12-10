// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The error answer, written to the console.
 */

#include "Communication/error_message.h"

#include "Communication/console.h"
#include "WordclockPlatform.h"
#include "utl/utility.h"

namespace error_message {
namespace {

void SendSpace() { console::Print(' '); }
void SendColon() { console::Print(':'); }
void SendEqual() { console::Print('='); }

void Send(ApiType api) {
  // F() keeps the text in flash on the AVR; the ESP32's and the RP2350's cores define it as a cast.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  console::Print(F("Api"));
  SendEqual();
  console::Print(utl::to_underlying(api));
}

}  // namespace

void Send(ErrorType error, bool append_space) {
  // As above, F() is a cast on the ESP32 and the RP2350.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  console::Print(F("Error"));
  SendEqual();
  console::Print(utl::to_underlying(error));
  if (append_space) {
    SendSpace();
  }
}

void Send(char option_short_name, ErrorType error, bool append_space) {
  Send(error, false);
  SendColon();
  console::Print(option_short_name);
  if (append_space) {
    SendSpace();
  }
}

void Send(MsgParameter parameter, ErrorType error, bool append_space) {
  Send(parameter.GetOptionShortName(), error, append_space);
}

void Send(utl::Status const& status, bool append_space) {
  if (status.IsOk()) {
    Send(ErrorType::kNoError, append_space);
  } else {
    Send(ErrorType::kUnknown, append_space);
  }
}

void CheckStatusAndSend(ApiType api, utl::Status const& status, ErrorType error,
                        bool append_space) {
  if (!status.IsOk()) {
    Send(api);
    SendColon();
    Send(error);
    if (append_space) {
      SendSpace();
    }
  }
}

void CheckStatusAndSend(char option_short_name, utl::Status const& status, ErrorType error,
                        bool append_space) {
  if (!status.IsOk()) {
    Send(option_short_name, error, append_space);
  }
}

}  // namespace error_message
