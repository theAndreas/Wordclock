// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The temperature as a string, in the form it is reported in and the one it is shown in.

#include "Temperature.h"

#include <gtest/gtest.h>
#include <stdint.h>

#include <string_view>

#include "TemperatureError.h"
#include "sim/DS3231.h"
#include "test/support/printers.h"
#include "utl/array.h"
#include "utl/index_error.h"
#include "utl/span.h"

namespace {

/*!
 * Test that the temperature is written as a string in both forms, the reported and the shown, and
 * that a buffer one char short of each is refused. How a real register pair becomes a reading is
 * checked in the ESP32 host tests, where there is a driver to read it with.
 *
 * - No reading, which a clock built without the chip never has: no temperature, and no string.
 * - The simulated reading: the reported form, with no degree sign.
 * - Below zero and below one degree: the sign and the leading zero kept.
 * - The lowest reading the type holds: written whole, in both forms.
 * - A buffer one char short of each form, and one with no room: refused, and left empty.
 */
TEST(TemperatureTest, WritesAReadingInBothFormsAndRefusesAShortBuffer) {
  Temperature& temperature{Temperature::GetInstance()};

  DS3231::ClearSimulatedTemperature();
  temperature.Task();
  utl::array<char, Temperature::kStringLength> none{{'x'}};
  EXPECT_TRUE((temperature.GetTemperature().status() == TemperatureError::kNoReading) &&
              (temperature.GetTemperatureString(none) == TemperatureError::kNoReading) &&
              (none[0] == '\0'))
      << "without a reading there is no temperature, and no string of one";

  /*
   * The reported form must stay free of the degree sign: it travels the web socket, and
   * a text frame carrying a raw Latin-1 byte is closed by the browser as invalid UTF-8
   * rather than drawn. This is the one assertion standing between that and a regression.
   */
  DS3231::SetSimulatedTemperature(215);
  temperature.Task();
  utl::array<char, Temperature::kStringLength> reported{};
  EXPECT_TRUE(temperature.GetTemperatureString(reported).IsOk() &&
              ("21.5C" == std::string_view{reported.data()}))
      << "the reported reading must carry no degree sign";

  // Below zero and below one degree: the sign and each part of the number are written apart,
  // and each part has to end where its digits do.
  DS3231::SetSimulatedTemperature(-5);
  temperature.Task();
  EXPECT_TRUE(temperature.GetTemperatureString(reported).IsOk() &&
              ("-0.5C" == std::string_view{reported.data()}))
      << "a reading below zero must keep its sign and its leading zero";

  // The lowest reading the type holds, which the buffers are sized for, and whose magnitude
  // has no twin in its own type.
  DS3231::SetSimulatedTemperature(INT16_MIN);
  temperature.Task();
  EXPECT_TRUE(temperature.GetTemperatureString(reported).IsOk() &&
              ("-3276.8C" == std::string_view{reported.data()}))
      << "the lowest reading must be written whole";
  utl::array<char, Temperature::kStringToShowLength> shown{};
  // \260 is the degree sign, 0xB0: an octal escape ends after three digits, a hex one would take
  // the C as a digit too.
  EXPECT_TRUE(temperature.GetTemperatureStringToShow(shown).IsOk() &&
              ("-3276.8\260C" == std::string_view{shown.data()}))
      << "and so must its shown form";

  // One char short of what each form needs: refused, and left an empty string.
  utl::array<char, Temperature::kStringLength - 1u> short_by_one{{'x'}};
  EXPECT_TRUE((temperature.GetTemperatureString(short_by_one) == utl::IndexError::kOutOfRange) &&
              (short_by_one[0] == '\0'))
      << "a buffer too short for the reading must be refused and emptied";
  EXPECT_EQ(temperature.GetTemperatureString(utl::span<char>{}), utl::IndexError::kOutOfRange)
      << "a buffer with no room at all must be refused without a write";
  utl::array<char, Temperature::kStringToShowLength - 1u> shown_short_by_one{{'x'}};
  EXPECT_TRUE((temperature.GetTemperatureStringToShow(shown_short_by_one) ==
               utl::IndexError::kOutOfRange) &&
              (shown_short_by_one[0] == '\0'))
      << "the shown form needs its degree sign's byte as well";

  // Left without a reading, as it was found, for a run of every case in one process.
  DS3231::ClearSimulatedTemperature();
  temperature.Task();
}

}  // namespace
