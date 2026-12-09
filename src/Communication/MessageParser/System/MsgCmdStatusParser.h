// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the clock can say about itself.
 *
 * Everything a remote procedure call cannot answer. Its answer is "RpcId=<id> Error=<code>" and
 * carries no value, so the readings that were reachable nowhere else - what the light sensor
 * measures, what the clock chip measures, which firmware is running - are a command with the same
 * query semantics as every other one instead.
 *
 * It is read-only, and its parameter table is empty rather than filled with fields that are
 * ignored: an option sent to it is answered with ErrorType::kParameterUnknown by the base parser,
 * which is what a caller trying to set a reading should hear. The field names still exist - in the
 * message catalog, marked read-only - so a front end can read the answer back through them without
 * offering them as inputs.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_SYSTEM_MSGCMDSTATUSPARSER_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_SYSTEM_MSGCMDSTATUSPARSER_H_

#include <stdint.h>

#include "Illuminance.h"
#include "MsgParameterParser.h"
#include "System.h"
#include "Temperature.h"
#include "Uptime.h"
#include "Version.h"
#include "WordclockPlatform.h"
#include "utl/array.h"
#include "utl/result.h"

/*!
 * \brief The number of options in the parameter table of the status command: none, as the command
 *        takes nothing; see the file header.
 */
constexpr size_t kMsgCmdStatusParserParameterTableSize{0u};

/*!
 * \brief The parser of command 12, the status command: answers what the clock can say about itself.
 *
 * It takes no option. Its parameter table is empty, so MsgParameterParser answers every option
 * with `Error=3:<option>`, ErrorType::kParameterUnknown, as `12 -V1` is answered with
 * `Error=3:V`, and the private `HandleParameter()` is never called. MsgCmdParser makes the parser
 * and calls Parse(), Process() and SendAnswer() in this order, so an error answered for an option
 * stands in the line before the fields of the answer.
 *
 * The number holds while every overlay is built in; one whose `OVERLAYS_SUPPORT_*` switch is
 * 0 moves the commands behind it down by one.
 */
class MsgCmdStatusParser
    : public MsgParameterParser<MsgCmdStatusParser, kMsgCmdStatusParserParameterTableSize> {
 private:
  friend MsgParameterParser<MsgCmdStatusParser, kMsgCmdStatusParserParameterTableSize>;

  static constexpr char kVersionShortName{'V'};
  static constexpr char kUptimeDaysShortName{'U'};
  static constexpr char kUptimeHoursShortName{'H'};
  static constexpr char kUptimeMinutesShortName{'N'};
  static constexpr char kIlluminanceShortName{'I'};
  static constexpr char kTemperatureShortName{'T'};
  static constexpr char kAddressShortName{'A'};
  static constexpr char kLinkQualityShortName{'Q'};
  static constexpr char kFreeMemoryShortName{'M'};

  static constexpr ParameterTableType kParameterTable PROGMEM{};

  // Never called - the table above has nothing to match an option against - but the base
  // parser instantiates both, so both have to exist.
  static void HandleParameter(char /*parameter_short_name*/, char const* /*argument*/,
                              PositionType /*length*/) {}
  static void HandleParameter(char /*parameter_short_name*/, uint8_t /*argument*/) {}

 public:
  /*!
   * \brief Makes the parser for the options in `parameter`.
   *
   * \param[in] parameter The parameter string, terminated by a null character; the parser keeps the
   *                      pointer and reads it in Parse().
   */
  explicit constexpr MsgCmdStatusParser(char const* parameter)
      : MsgParameterParser{kParameterTable, parameter} {}

  /*!
   * \brief Sends a number field of the answer, or the field empty where there is no number.
   *
   * \param[in] short_name The short name of the field.
   * \param[in] number What the getter returned: a number is sent, an error as an empty field.
   * \param[in] append_space True to send a space after the field.
   */
  static void SendAnswerNumber(char short_name, utl::Result<uint16_t> const& number,
                               bool append_space = true) {
    if (number.IsOk()) {
      SendAnswerParameter(short_name, number.value(), append_space);
    } else {
      SendAnswerParameter(short_name, "", append_space);
    }
  }

  /*!
   * \brief Sends the answer: the fields that follow the command number.
   *
   * It sends `V=<version> U=<days> H=<hours> N=<minutes> I=<lux> T=<temperature> A=<address>
   * Q=<link quality> M=<free memory>`:
   * - `V`: the firmware version, WORDCLOCK_VERSION.
   * - `U`, `H` and `N`: the uptime, as whole days, the hours beyond them and the minutes beyond
   *   those.
   * - `I`: the illuminance the light sensor read last, in lux.
   * - `T`: the temperature of the clock chip, as `23.4C`; empty while there is no reading.
   * - `A`: the address of the clock in its network; empty while it has none.
   * - `Q`: the received signal strength, in dBm; empty while there is no network.
   * - `M`: the free memory, in kibibytes; empty where System cannot tell, as in the simulator.
   *
   * Every field that can be absent is sent empty rather than as a zero that reads like a value:
   * no chip, no network, no answer. The getters write the terminator either way, so what is sent
   * after a refusal is the empty string.
   *
   * A space follows each field but the last; MsgCmdParser ends the line.
   */
  static void SendAnswer() {
    System const& system{System::GetInstance()};

    // Uninitialised, as each is written before it is read: zeroing the three cost 128 bytes of AVR
    // flash, the first alone 10. cppcheck takes the span made of each for a read of it.
    // NOLINTBEGIN(cppcoreguidelines-pro-type-member-init)
    utl::array<char, Temperature::kStringLength> temperature_string;
    utl::array<char, System::kAddressStringLength> address_string;
    utl::array<char, System::kLinkQualityStringLength> link_quality_string;
    // NOLINTEND(cppcoreguidelines-pro-type-member-init)

    /*
     * Every value is fetched before anything is sent, rather than inside the call that
     * sends it: an out parameter and the status that says whether it was written are two
     * arguments of the same call, and which of them is evaluated first is not the
     * compiler's to be trusted with - it reported a zero uptime where a fetched one was
     * right beside it. A string that is not written is empty, so only the status of
     * the temperature is not kept.
     */
    // cppcheck-suppress-begin uninitvar
    (void)Temperature::GetInstance().GetTemperatureString(temperature_string);
    utl::Result<uint16_t> const free_memory{system.GetFreeMemoryInKibibytes()};
    bool const has_address{system.GetNetworkAddress(address_string).IsOk()};
    bool const has_link_quality{system.GetLinkQuality(link_quality_string).IsOk()};
    // cppcheck-suppress-end uninitvar

    SendAnswerParameter(kVersionShortName, WORDCLOCK_VERSION);
    // Counted in the core rather than asked of the platform, so there is no status
    // to weigh: every build has an uptime, and it is always an answer.
    Uptime const& uptime{Uptime::GetInstance()};
    SendAnswerParameter(kUptimeDaysShortName, uptime.GetDays());
    SendAnswerParameter(kUptimeHoursShortName, uptime.GetHours());
    SendAnswerParameter(kUptimeMinutesShortName, uptime.GetMinutes());
    SendAnswerParameter(kIlluminanceShortName, Illuminance::GetInstance().GetIlluminance());
    SendAnswerParameter(kTemperatureShortName, temperature_string.data());
    SendAnswerParameter(kAddressShortName, has_address ? address_string.data() : "");
    SendAnswerParameter(kLinkQualityShortName, has_link_quality ? link_quality_string.data() : "");
    // Last field before the command parser's terminating println(), so no trailing
    // separator space.
    SendAnswerNumber(kFreeMemoryShortName, free_memory, false);
  }

  /*!
   * \brief Completes the command once Parse() has read its options.
   *
   * Nothing is left to do: the command takes no option.
   */
  static void Process() {}
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGEPARSER_SYSTEM_MSGCMDSTATUSPARSER_H_
