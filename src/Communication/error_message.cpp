// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The error answer, written to Serial.
 */

#include "Communication/error_message.h"

#include "WordclockPlatform.h"
#include "utl/utility.h"

namespace error_message {
namespace {

void SendSpace() { Serial.print(' '); }
void SendColon() { Serial.print(':'); }
void SendEqual() { Serial.print('='); }

void Send(ApiType api) {
  Serial.print(F("Api"));
  SendEqual();
  Serial.print(utl::to_underlying(api));
}

}  // namespace

void Send(ErrorType error, bool append_space) {
  Serial.print(F("Error"));
  SendEqual();
  Serial.print(utl::to_underlying(error));
  if (append_space) {
    SendSpace();
  }
}

void Send(char option_short_name, ErrorType error, bool append_space) {
  Send(error, false);
  SendColon();
  Serial.print(option_short_name);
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
