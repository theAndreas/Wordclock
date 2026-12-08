// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Temperature of the DS3231 real time clock chip.
 */

// clang-format off
/* Ahead of DS3231.h, which pulls in the Arduino.h that binds Serial to a macro. */
#include <Wire.h>

#include "DS3231.h"
#include "I2cBus.h"
#include "I2cError.h"
#include "RealTimeClockError.h"
#include "utl/array.h"
#include "utl/bit.h"
#include "utl/utility.h"
// clang-format on

namespace {
/* Wire reports zero from endTransmission() when the slave acknowledged. */
constexpr uint8_t kWireTransmissionSuccess{0u};

/* Where each field sits in the seven-register block that is read and written in one go. */
constexpr byte kRegisterSeconds{0u};
constexpr byte kRegisterMinutes{1u};
constexpr byte kRegisterHours{2u};
constexpr byte kRegisterWeekday{3u};
constexpr byte kRegisterDay{4u};
constexpr byte kRegisterMonth{5u};
constexpr byte kRegisterYear{6u};

/* The number of registers of the date and time block, and of the temperature pair. */
constexpr byte kDateTimeNumberOfBytes{7u};
constexpr byte kTemperatureNumberOfBytes{2u};

/*
 * The bits beside the value in the registers that carry one: the hours register selects
 * 12-hour mode in bit 6 and holds the AM/PM or the tens bit in bit 5, and the month
 * register carries the century in bit 7. Both are masked off on the way in and left at
 * zero on the way out - the clock runs in 24-hour mode, and ClockDate covers 2000 to 2099,
 * which is exactly the century the chip counts in with that bit clear.
 */
constexpr byte kHoursValueMask{0b00111111u};
constexpr byte kMonthValueMask{0b00011111u};

// The chip keeps two year digits and a century bit; ClockDate covers 2000 to 2099, so the
// bit is always clear and the century is this constant.
constexpr ClockDateTime::YearType kYearOfCentury{2000u};

// The chip counts weekdays from one, ClockDate from zero. Neither says which day is
// first, and nothing reads the register back, so only the range has to match.
constexpr byte kWeekdayOffset{1u};

/*
 * What the registers hold is a date only if every field lies in its range - a fresh chip reads
 * 0x00 everywhere, which is month zero and day zero - so all of them are checked before the first
 * is taken. The weekday register is ignored.
 */
utl::Status ToDateTime(utl::array<byte, kDateTimeNumberOfBytes> const& registers,
                       ClockDateTime& date_time) {
  ClockTime::HourType const hour{
      DS3231::FromBcd(utl::Bit<byte>::ReadBitGroup(registers[kRegisterHours], kHoursValueMask))};
  ClockTime::MinuteType const minute{DS3231::FromBcd(registers[kRegisterMinutes])};
  ClockTime::SecondType const second{DS3231::FromBcd(registers[kRegisterSeconds])};
  ClockDate::YearType const year{
      static_cast<ClockDate::YearType>(kYearOfCentury + DS3231::FromBcd(registers[kRegisterYear]))};
  ClockDate::MonthType const month{
      DS3231::FromBcd(utl::Bit<byte>::ReadBitGroup(registers[kRegisterMonth], kMonthValueMask))};
  ClockDate::DayType const day{DS3231::FromBcd(registers[kRegisterDay])};

  if (!ClockTime::IsTimeValid(hour, minute, second)) {
    return RealTimeClockError::kInvalidTime;
  }
  if (!ClockDate::IsDateValid(year, month, day)) {
    return RealTimeClockError::kInvalidDate;
  }

  date_time.SetTime(ClockTime{hour, minute, second});
  date_time.SetDate(ClockDate{year, month, day});
  return utl::Status::Ok();
}

}  // namespace

void DS3231::Task() {
  if (StartBus().IsOk()) {
    ReadTemperature();
  }
}

utl::Status DS3231::GetDateTime(ClockDateTime& date_time) {
  utl::array<byte, kDateTimeNumberOfBytes> registers{};
  utl::Status const status{StartBus().AndThen(CheckOscillatorRunning).AndThen([&registers] {
    return ReadRegisters(kRegSeconds, registers);
  })};
  if (!status.IsOk()) {
    return status;
  }

  return ToDateTime(registers, date_time);
}

utl::Status DS3231::SetDateTime(ClockDateTime const& date_time) {
  utl::array<byte, kDateTimeNumberOfBytes> registers{};

  registers[kRegisterSeconds] = ToBcd(date_time.GetTimeSecond());
  registers[kRegisterMinutes] = ToBcd(date_time.GetTimeMinute());
  registers[kRegisterHours] = ToBcd(date_time.GetTimeHour());
  registers[kRegisterWeekday] =
      ToBcd(static_cast<byte>(utl::to_underlying(date_time.GetDateWeekday()) + kWeekdayOffset));
  registers[kRegisterDay] = ToBcd(date_time.GetDateDay());
  registers[kRegisterMonth] = ToBcd(date_time.GetDateMonth());
  registers[kRegisterYear] = ToBcd(static_cast<byte>(date_time.GetDateYear() - kYearOfCentury));

  return StartBus()
      .AndThen([&registers] { return WriteRegisters(kRegSeconds, registers); })
      .AndThen(ClearOscillatorStopped);
}

/*
 * Opens the I2C bus, once; Ok if the bus is available. Shared with the light sensor, and
 * whichever of the two runs first opens it.
 */
utl::Status DS3231::StartBus() {
  if (bus_started_) {
    return utl::Status::Ok();
  }

  utl::Status const status{
      I2cBus::Open(DS3231_I2C_PIN_SDA, DS3231_I2C_PIN_SCL, DS3231_I2C_FREQUENCY_HZ)};
  bus_started_ = status.IsOk();
  return status;
}

/*
 * Reads a block of registers, starting at one of them; Ok if the chip acknowledged and
 * handed over every byte. Two transfers rather than one with a repeated start: the chip's
 * address pointer keeps what was written to it, so a write of the register number followed
 * by a plain read lands in the same place, and this way the code does not depend on the
 * Wire implementation's repeated-start support.
 */
utl::Status DS3231::ReadRegisters(byte register_address, utl::span<byte> values) {
  auto const length{static_cast<byte>(values.size())};
  Wire.beginTransmission(static_cast<uint8_t>(DS3231_I2C_ADDR));
  Wire.write(static_cast<uint8_t>(register_address));

  if (Wire.endTransmission() != kWireTransmissionSuccess) {
    return I2cError::kNoAcknowledge;
  }

  if (Wire.requestFrom(static_cast<uint8_t>(DS3231_I2C_ADDR), static_cast<size_t>(length)) !=
      length) {
    return I2cError::kShortRead;
  }

  for (uint_fast8_t index{0u}; index < length; index++) {
    values[index] = static_cast<byte>(Wire.read());
  }

  return utl::Status::Ok();
}

// Writes a block of registers, starting at one of them; Ok if the chip acknowledged the
// whole transfer.
utl::Status DS3231::WriteRegisters(byte register_address, utl::span<byte const> values) {
  Wire.beginTransmission(static_cast<uint8_t>(DS3231_I2C_ADDR));
  Wire.write(static_cast<uint8_t>(register_address));

  for (byte const value : values) {
    Wire.write(static_cast<uint8_t>(value));
  }

  if (Wire.endTransmission() != kWireTransmissionSuccess) {
    return I2cError::kNoAcknowledge;
  }

  return utl::Status::Ok();
}

/*
 * Asks the chip whether it lost track of the time: RealTimeClockError::kOscillatorStopped if
 * what it counted is not to be used, or the bus's error if it cannot be asked. The flag is set
 * by the chip itself whenever its oscillator was not running - a first power-up, or a battery
 * that ran out - and it stays set until somebody clears it.
 */
utl::Status DS3231::CheckOscillatorRunning() {
  byte status{0u};

  return ReadRegisters(kRegStatus, utl::span<byte>{&status, 1u})
      .AndThen([&status]() -> utl::Status {
        if (utl::Bit<byte>::ReadBitGroup(status, kStatusOscillatorStoppedMask) != 0u) {
          return RealTimeClockError::kOscillatorStopped;
        }
        return utl::Status::Ok();
      });
}

/*
 * Declares what the chip counts believable again; Ok if the flag is cleared. Read, modify,
 * write rather than a plain write: the register carries the alarm flags and the square wave
 * setting beside this bit, and a clock that clobbered them would switch off somebody else's
 * alarm.
 */
utl::Status DS3231::ClearOscillatorStopped() {
  byte status{0u};

  return ReadRegisters(kRegStatus, utl::span<byte>{&status, 1u}).AndThen([&status] {
    status =
        utl::Bit<byte>::ReadBitGroup(status, utl::Bit<byte>::Invert(kStatusOscillatorStoppedMask));
    return WriteRegisters(kRegStatus, utl::span<byte const>{&status, 1u});
  });
}

/*
 * Reads the temperature register pair, if both bytes arrive. A chip that does not
 * answer leaves the last reading in place, including its validity: the overlay would
 * otherwise disappear for one period because of a single lost transfer, which is a worse
 * answer than a value that is a few minutes old on something that changes as slowly as a
 * room does.
 */
void DS3231::ReadTemperature() {
  utl::array<byte, kTemperatureNumberOfBytes> registers{};

  if (ReadRegisters(kRegTemperatureMsb, registers).IsOk()) {
    temperature_ = ToTenths(static_cast<int8_t>(registers[0u]), registers[1u]);
    temperature_valid_ = true;
  }
}
