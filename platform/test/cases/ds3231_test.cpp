// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * The clock chip and what the firmware makes of it: the temperature the overlay shows, and
 * the time it keeps over a power cut. What these checks are here for is the part no
 * arithmetic in a header can show - which register a transfer is aimed at, what a chip that
 * says its time is worthless does to the answer, and that a reading survives the trip as
 * the string it is read back as.
 */
#include "DS3231.h"

#include <Wire.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "Arduino.h"
#include "I2cError.h"
#include "OverlayError.h"
#include "Overlays.h"
#include "RealTimeClockError.h"
#include "Temperature.h"
#include "TemperatureError.h"

/* What Wire's endTransmission() answers when no device acknowledged the address. */
constexpr uint8_t kAddressNotAcknowledged{2u};

/* One temperature reading, handed over the way the chip would. */
static void AnswerWith(uint8_t degrees, uint8_t fraction) {
  Wire.respondWith({degrees, fraction});
  Wire.Written.clear();
  Temperature::GetInstance().Task();
}

// The status register first, then the seven time registers - the order the driver reads
// them in, out of one prepared buffer.
static void AnswerWithTime(uint8_t status, std::vector<uint8_t> registers) {
  registers.insert(registers.begin(), status);
  Wire.respondWith(registers);
  Wire.Written.clear();
}

TEST(Ds3231Test, Temperature) {
  Temperature& temperature = Temperature::GetInstance();
  Overlays& overlays = Overlays::GetInstance();

  // A bus with nothing on it: requestFrom() hands back no bytes, and nothing must look
  // like a measurement afterwards.
  Wire.respondWith({});
  temperature.Task();
  EXPECT_FALSE(temperature.IsTemperatureAvailable()) << "a silent bus leaves no reading behind";
  char none[Temperature::kStringLength]{'x'};
  EXPECT_TRUE(temperature.GetTemperature().status() == TemperatureError::kNoReading &&
              temperature.GetTemperatureString(none) == TemperatureError::kNoReading &&
              none[0] == '\0')
      << "so there is no temperature, and no string of one";

  overlays.SetTemperatureIsActive(true);
  EXPECT_EQ(overlays.ShowTemperatureNow(), OverlayError::kNothingToShow)
      << "without a reading the overlay stays away";

  /* The datasheet's own example: 25.25 degrees, which the firmware keeps in tenths. */
  AnswerWith(0x19u, 0x40u);
  EXPECT_TRUE(temperature.IsTemperatureAvailable()) << "an answered read gives a reading";

  EXPECT_EQ(temperature.GetTemperature().ValueOr(0), 252)
      << "the register pair reads as 25.2 degrees";
  EXPECT_TRUE(Wire.Written.size() >= 2u && Wire.Written[1] == DS3231::kRegTemperatureMsb)
      << "the read is addressed at the temperature register";

  EXPECT_TRUE(overlays.ShowTemperatureNow().IsOk()) << "with a reading the overlay starts";
  // Split around the escape on purpose: "\xB0C" would swallow the C as a third hex digit
  // and stop compiling, which is the trap this string invites.
  EXPECT_EQ(strcmp(overlays.GetTemperatureString(),
                   "25.2\xB0"
                   "C"),
            0)
      << "the overlay shows the reading with one decimal";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "the overlay ends again";

  /*
   * Below zero the whole degrees are more negative than the reading, and the quarters
   * count upwards from there - so the sign belongs in front of the string and nowhere
   * else in it.
   */
  AnswerWith(0xFEu, 0x80u);
  EXPECT_TRUE(overlays.ShowTemperatureNow().IsOk()) << "the overlay starts on a reading below zero";
  EXPECT_EQ(strcmp(overlays.GetTemperatureString(),
                   "-1.5\xB0"
                   "C"),
            0)
      << "a reading below zero carries exactly one minus";
  EXPECT_TRUE(overlays.Abort().IsOk()) << "the overlay ends again";

  // A dropped transfer keeps the last reading rather than taking the overlay away for a
  // whole period - the room does not change while one transfer is lost.
  Wire.respondWith({});
  temperature.Task();
  EXPECT_TRUE(temperature.IsTemperatureAvailable()) << "a lost transfer keeps the last reading";

  overlays.SetTemperatureIsActive(false);
}

TEST(Ds3231Test, TimeRegisters) {
  DS3231 chip;
  ClockDateTime date_time;

  // 14 August 2026, 09:41:07 UTC - a Friday, which is what the weekday register has to
  // come out as when it is written back below.
  std::vector<uint8_t> const registers{0x07u, 0x41u, 0x09u, 0x06u, 0x14u, 0x08u, 0x26u};

  AnswerWithTime(0x00u, registers);
  EXPECT_TRUE(chip.GetDateTime(date_time).IsOk()) << "a running chip hands its time over";
  EXPECT_TRUE(date_time.GetDateYear() == 2026u && date_time.GetDateMonth() == 8u &&
              date_time.GetDateDay() == 14u)
      << "the date registers read as the date they hold";
  EXPECT_TRUE(date_time.GetTimeHour() == 9u && date_time.GetTimeMinute() == 41u &&
              date_time.GetTimeSecond() == 7u)
      << "the time registers read as the time they hold";
  EXPECT_TRUE(Wire.Written.size() >= 4u && Wire.Written[1] == DS3231::kRegStatus &&
              Wire.Written[3] == DS3231::kRegSeconds)
      << "the status register is asked before the time block";

  /*
   * The flag the chip sets when its oscillator stood still. The registers below it still
   * read like a date - they are the same ones as above - so taking them would set the
   * clock to whenever the battery gave out.
   */
  AnswerWithTime(utl::to_integer<uint8_t>(DS3231::kStatusOscillatorStoppedMask), registers);
  EXPECT_EQ(chip.GetDateTime(date_time), RealTimeClockError::kOscillatorStopped)
      << "a stopped oscillator makes the time unusable";

  // A chip that was never written reads zero everywhere, which is month zero and day
  // zero. ClockDate rejects both, and that is what has to reach the caller.
  AnswerWithTime(0x00u, {0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u});
  EXPECT_EQ(chip.GetDateTime(date_time), RealTimeClockError::kInvalidDate)
      << "an unwritten chip is not a date";

  // Hour 24, beside a date that is one: the time is checked on its own.
  AnswerWithTime(0x00u, {0x07u, 0x41u, 0x24u, 0x06u, 0x14u, 0x08u, 0x26u});
  EXPECT_EQ(chip.GetDateTime(date_time), RealTimeClockError::kInvalidTime)
      << "an hour of 24 is not a time";

  EXPECT_EQ(chip.GetDateTime(date_time), I2cError::kShortRead)
      << "a silent bus is not a date either";

  // A chip that does not acknowledge its address is not asked for the time block at all.
  AnswerWithTime(0x00u, registers);
  Wire.TransmissionAnswer = kAddressNotAcknowledged;
  EXPECT_EQ(chip.GetDateTime(date_time), I2cError::kNoAcknowledge)
      << "nor is a chip that does not answer its address";
  Wire.TransmissionAnswer = 0u;
}

TEST(Ds3231Test, WritingTheTime) {
  DS3231 chip;
  ClockDateTime date_time;

  date_time.SetDateYear(2026u);
  date_time.SetDateMonth(8u);
  date_time.SetDateDay(14u);
  date_time.SetTimeHour(9u);
  date_time.SetTimeMinute(41u);
  date_time.SetTimeSecond(7u);

  /*
   * Read back by the flag-clearing that follows the write. Two bits set: the one that
   * says the oscillator stopped, and one of the alarm flags beside it, which must
   * survive.
   */
  Wire.respondWith({0x88u});
  Wire.Written.clear();
  EXPECT_TRUE(chip.SetDateTime(date_time).IsOk()) << "the chip takes a time";

  // Address, register number, seven values - all in BCD, and the weekday counted from
  // one where ClockDate counts from zero. Friday is 5 there, 6 here.
  std::vector<uint8_t> const expected{
      DS3231_I2C_ADDR, DS3231::kRegSeconds, 0x07u, 0x41u, 0x09u, 0x06u, 0x14u, 0x08u, 0x26u};
  EXPECT_TRUE(Wire.Written.size() >= expected.size() &&
              std::equal(expected.begin(), expected.end(), Wire.Written.begin()))
      << "the time goes out as the register block the chip expects";

  /* And the flag is cleared afterwards, with the bit beside it left alone. */
  EXPECT_TRUE(Wire.Written.size() == expected.size() + 5u &&
              Wire.Written[expected.size() + 1u] == DS3231::kRegStatus &&
              Wire.Written[expected.size() + 4u] == 0x08u)
      << "the stopped flag is cleared and the alarm flag beside it kept";

  Wire.TransmissionAnswer = kAddressNotAcknowledged;
  EXPECT_EQ(chip.SetDateTime(date_time), I2cError::kNoAcknowledge)
      << "a chip that does not answer its address does not take the time";
  Wire.TransmissionAnswer = 0u;
}
