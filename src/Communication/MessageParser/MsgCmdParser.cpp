// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief How a command is told apart and handed to its parser.
 */

#include "MsgCmdParser.h"

#include "Communication/console.h"
#include "Communication/error_message.h"
#include "MsgCmdAnimationParser.h"
#include "MsgCmdClockModeParser.h"
#include "MsgCmdColorCycleParser.h"
#include "MsgCmdConsoleParser.h"
#include "MsgCmdDateParser.h"
#include "MsgCmdDisplayBrightnessParser.h"
#include "MsgCmdDisplayColorParser.h"
#include "MsgCmdDisplayPixelParser.h"
#include "MsgCmdNetworkParser.h"
#include "MsgCmdNightSwitchParser.h"
#include "MsgCmdRemoteProcedureCallParser.h"
#include "MsgCmdStatusParser.h"
#include "MsgCmdTimeParser.h"
#include "Overlays.h"
#include "utl/command/command_answer.h"
#include "utl/utility.h"
#if OVERLAYS_SUPPORT_DATE
#include "MsgCmdOverlayDateParser.h"
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
#include "MsgCmdOverlayTemperatureParser.h"
#endif
#if OVERLAYS_SUPPORT_TEXT
#include "MsgCmdOverlayTextParser.h"
#endif

namespace {
/*
 * Every command parser shares the same lifecycle: construct from the parameter
 * string, then parse -> Process -> SendAnswer. This helper runs that sequence so
 * the dispatch below stays a flat table instead of a copy-pasted if/else chain.
 */
template <typename ParserType>
void DispatchCommand(char const* parameter, utl::CommandAnswer& answer) {
  ParserType parser{parameter};
  parser.Parse(answer);
  parser.Process(answer);
  parser.SendAnswer(answer);
}
}  // namespace

// Long, as one case per command is: split up, a command would have to be looked for in several
// places.
// NOLINTNEXTLINE(readability-function-size)
void MsgCmdParser::Parse() {
  CommandType const command{GetCommand()};
  char const* parameter{GetParameter()};
  utl::CommandAnswer answer{console::Print};

  if (command != CommandType::kNone) {
    answer.PrintCommand(utl::to_underlying(command));
  }

  switch (command) {
    case CommandType::kRemoteProcedureCall:
      DispatchCommand<MsgCmdRemoteProcedureCallParser>(parameter, answer);
      break;
    case CommandType::kDisplayColor:
      DispatchCommand<MsgCmdDisplayColorParser>(parameter, answer);
      break;
    case CommandType::kDisplayBrightness:
      DispatchCommand<MsgCmdDisplayBrightnessParser>(parameter, answer);
      break;
    case CommandType::kDisplayPixel:
      DispatchCommand<MsgCmdDisplayPixelParser>(parameter, answer);
      break;
    case CommandType::kAnimation:
      DispatchCommand<MsgCmdAnimationParser>(parameter, answer);
      break;
    case CommandType::kClockMode:
      DispatchCommand<MsgCmdClockModeParser>(parameter, answer);
      break;
    case CommandType::kTime:
      DispatchCommand<MsgCmdTimeParser>(parameter, answer);
      break;
    case CommandType::kDate:
      DispatchCommand<MsgCmdDateParser>(parameter, answer);
      break;
    case CommandType::kStatus:
      DispatchCommand<MsgCmdStatusParser>(parameter, answer);
      break;
    case CommandType::kNetwork:
      DispatchCommand<MsgCmdNetworkParser>(parameter, answer);
      break;
    case CommandType::kNightSwitch:
      DispatchCommand<MsgCmdNightSwitchParser>(parameter, answer);
      break;
    case CommandType::kColorCycle:
      DispatchCommand<MsgCmdColorCycleParser>(parameter, answer);
      break;
    case CommandType::kConsole:
      DispatchCommand<MsgCmdConsoleParser>(parameter, answer);
      break;
#if OVERLAYS_SUPPORT_DATE
    case CommandType::kOverlayDate:
      DispatchCommand<MsgCmdOverlayDateParser>(parameter, answer);
      break;
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
    case CommandType::kOverlayTemperature:
      DispatchCommand<MsgCmdOverlayTemperatureParser>(parameter, answer);
      break;
#endif
#if OVERLAYS_SUPPORT_TEXT
    case CommandType::kOverlayText:
      DispatchCommand<MsgCmdOverlayTextParser>(parameter, answer);
      break;
#endif
    default:
      error_message::Send(answer, error_message::ErrorType::kWrongCommand);
      break;
  }

  // The line end of the platform's port, rather than CommandAnswer::End(), whose CR LF would reach
  // the port as two chars, which a backend that turns an LF into its own line end would double.
  console::PrintLine();
}
