// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Communication/MessageParser/MsgCmdParserTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COMMUNICATION_MESSAGEPARSER_MSGCMDPARSERFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COMMUNICATION_MESSAGEPARSER_MSGCMDPARSERFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <string>

#include "Message.h"
#include "MsgCmdParser.h"
#include "MsgCmdRemoteProcedureCallParser.h"
#include "Overlays.h"
#include "Pixel.h"
#include "RealTimeClock.h"
#include "utl/utility.h"

/*
 * What is checked is what a command changes, not what it answers. The simulator's port collects
 * no output until its window is attached, and none is here; the answers are what the host suites
 * of the two networked backends read off the socket.
 *
 * A line is sent the whole way a received one takes, and what it changed read back.
 */
class MsgCmdParserTest : public testing::Test {
 protected:
  using CommandType = MsgCmdParser::CommandType;
  using RpcIdType = MsgCmdRemoteProcedureCallParser::RpcIdType;

  /*
   * The numbers the parsers' documentation, the console and the panel give - pinned, because
   * inserting an enumerator moves every number behind it and nothing else would notice. What
   * moves is what somebody has written down. The last of each list is pinned too, which is what
   * catches an insertion anywhere before it; appending stays free.
   */
  static_assert(utl::to_underlying(RpcIdType::kDisplayEnable) == 3u,
                "procedure 3 switches the display on");
  static_assert(utl::to_underlying(RpcIdType::kPowerOn) == 20u, "procedure 20 asks for the supply");
  static_assert(utl::to_underlying(RpcIdType::kClockRefresh) == 22u,
                "procedure 22 redraws the time");
  static_assert(utl::to_underlying(RpcIdType::kNetworkReconnect) == 33u,
                "procedure 33 joins the network again");
  static_assert(utl::to_underlying(RpcIdType::kDisplayColorReset) == 40u,
                "procedure 40 resets the colour");
  static_assert(utl::to_underlying(RpcIdType::kOverlayShowpieceShow) == 41u,
                "procedure 41 shows the showpiece, the last");
#if OVERLAYS_SUPPORT_DATE && OVERLAYS_SUPPORT_TEMPERATURE && OVERLAYS_SUPPORT_TEXT && \
    OVERLAYS_SUPPORT_SHOWPIECE
  static_assert(utl::to_underlying(CommandType::kRemoteProcedureCall) == 1u,
                "command 1 is the procedure call");
  static_assert(utl::to_underlying(CommandType::kDisplayColor) == 2u,
                "command 2 is the display colour");
  static_assert(utl::to_underlying(CommandType::kDisplayBrightness) == 3u,
                "command 3 is the display brightness");
  static_assert(utl::to_underlying(CommandType::kDisplayPixel) == 4u,
                "command 4 is the display pixel");
  static_assert(utl::to_underlying(CommandType::kOverlayDate) == 5u,
                "command 5 is the date overlay");
  static_assert(utl::to_underlying(CommandType::kOverlayTemperature) == 6u,
                "command 6 is the temperature overlay");
  static_assert(utl::to_underlying(CommandType::kOverlayText) == 7u,
                "command 7 is the text overlay");
  static_assert(utl::to_underlying(CommandType::kClockMode) == 8u, "command 8 is the clock mode");
  static_assert(utl::to_underlying(CommandType::kAnimation) == 9u, "command 9 is the animation");
  static_assert(utl::to_underlying(CommandType::kTime) == 10u, "command 10 is the time");
  static_assert(utl::to_underlying(CommandType::kDate) == 11u, "command 11 is the date");
  static_assert(utl::to_underlying(CommandType::kStatus) == 12u, "command 12 is the status");
  static_assert(utl::to_underlying(CommandType::kNetwork) == 13u, "command 13 is the network");
  static_assert(utl::to_underlying(CommandType::kNightSwitch) == 14u,
                "command 14 is the night switch");
  static_assert(utl::to_underlying(CommandType::kColorCycle) == 15u,
                "command 15 is the colour cycle");
  static_assert(utl::to_underlying(CommandType::kConsole) == 16u, "command 16 is the console");
  static_assert(utl::to_underlying(CommandType::kOverlayShowpiece) == 17u,
                "command 17 is the showpiece overlay, the last");
#endif

  static std::string Option(char name, unsigned value) {
    return std::string("-") + name + std::to_string(value);
  }

  // The whole way a received line takes: into a Message as the port fills one, then MsgCmdParser,
  // which reads the number and hands the rest to the command's parser.
  static void Send(CommandType command, std::string const& options) {
    std::string const line = std::to_string(utl::to_underlying(command)) + " " + options;
    Message message;

    for (char const character : line) {
      EXPECT_TRUE(message.AddChar(character).IsOk())
          << "a test command must fit the message buffer";
    }
    MsgCmdParser(message).Parse();
  }

  static void Call(unsigned procedure) {
    Send(CommandType::kRemoteProcedureCall, Option('P', procedure));
  }

  static void Call(RpcIdType procedure) {
    Call(static_cast<unsigned>(utl::to_underlying(procedure)));
  }

  static bool IsTime(uint8_t hour, uint8_t minute, uint8_t second) {
    ClockTime const time{RealTimeClock::GetInstance().GetTime()};
    return (time.GetHour() == hour) && (time.GetMinute() == minute) && (time.GetSecond() == second);
  }

  static bool IsDate(uint16_t year, uint8_t month, uint8_t day) {
    ClockDate const date{RealTimeClock::GetInstance().GetDate()};
    return (date.GetYear() == year) && (date.GetMonth() == month) && (date.GetDay() == day);
  }

  static bool IsColor(Pixel color, uint8_t red, uint8_t green, uint8_t blue) {
    return (color.GetRed() == red) && (color.GetGreen() == green) && (color.GetBlue() == blue);
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COMMUNICATION_MESSAGEPARSER_MSGCMDPARSERFIXTURE_H_
