// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The clock chip: the time it counted, and the temperature it measures, see DS3231.h.
 */

#include "DS3231.h"

#include "RealTimeClockError.h"
#include "Twi.h"
#include "utl/array.h"
#include "utl/bit.h"
#include "utl/index_error.h"
#include "utl/utility.h"

namespace {
/* Where each field sits in the seven-register block that is read and written in one go. */
constexpr uint8_t kRegisterSeconds{0u};
constexpr uint8_t kRegisterMinutes{1u};
constexpr uint8_t kRegisterHours{2u};
constexpr uint8_t kRegisterWeekday{3u};
constexpr uint8_t kRegisterDay{4u};
constexpr uint8_t kRegisterMonth{5u};
constexpr uint8_t kRegisterYear{6u};

/* The number of registers of the date and time block, and of the temperature pair. */
constexpr uint8_t kDateTimeNumberOfBytes{7u};
constexpr uint8_t kTemperatureNumberOfBytes{2u};

/*
 * The bits beside the value in the registers that carry one: the hours register selects
 * 12-hour mode in bit 6 and holds the AM/PM or the tens bit in bit 5, and the month
 * register carries the century in bit 7. Both are masked off on the way in and left at
 * zero on the way out - the clock runs in 24-hour mode, and ClockDate covers 2000 to 2099,
 * which is exactly the century the chip counts in with that bit clear.
 */
constexpr utl::byte kHoursValueMask{0b00111111u};
constexpr utl::byte kMonthValueMask{0b00011111u};

// The chip keeps two year digits and a century bit; ClockDate covers 2000 to 2099, so the
// bit is always clear and the century is this constant.
constexpr ClockDateTime::YearType kYearOfCentury{2000u};

// The chip counts weekdays from one, ClockDate from zero. Neither says which day is
// first, and nothing reads the register back, so only the range has to match.
constexpr uint8_t kWeekdayOffset{1u};

/*
 * What the registers hold is a date only if every field lies in its range - a fresh chip reads
 * 0x00 everywhere, which is month zero and day zero - so all of them are checked before the first
 * is taken. The weekday register is ignored.
 */
utl::Status ToDateTime(utl::array<utl::byte, kDateTimeNumberOfBytes> const& registers,
                       ClockDateTime& date_time) {
  ClockTime::HourType const hour{DS3231::FromBcd(registers[kRegisterHours] & kHoursValueMask)};
  ClockTime::MinuteType const minute{DS3231::FromBcd(registers[kRegisterMinutes])};
  ClockTime::SecondType const second{DS3231::FromBcd(registers[kRegisterSeconds])};
  ClockDate::YearType const year{
      static_cast<ClockDate::YearType>(kYearOfCentury + DS3231::FromBcd(registers[kRegisterYear]))};
  ClockDate::MonthType const month{DS3231::FromBcd(registers[kRegisterMonth] & kMonthValueMask)};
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

/*
 * Opens the bus this chip shares with the light sensor. Idempotent, so whichever driver
 * runs first opens it and the other finds it open. Neither owns the bus, and neither can be
 * relied on to run at all on a board where only one of the two is fitted.
 */
void DS3231::StartBus() { Twi::GetInstance().Init(); }

utl::Status DS3231::ReadRegisters(uint8_t register_address, utl::span<utl::byte> values) {
  return Twi::GetInstance().ReadRegister(DS3231_I2C_ADDR, register_address, values);
}

/*
 * Writes a block of registers starting at one address. The block goes out in a single
 * transfer rather than register by register: the chip counts on while it is written, and
 * seven separate transfers would let the seconds roll over between two of them and leave the
 * chip holding a time assembled from two different ones.
 */
utl::Status DS3231::WriteRegisters(uint8_t register_address, utl::byte const* values,
                                   uint8_t length) {
  utl::array<utl::byte, kDateTimeNumberOfBytes + 1u> buffer{};

  if (length > kDateTimeNumberOfBytes) {
    return utl::IndexError::kOutOfRange;
  }

  buffer[0u] = static_cast<utl::byte>(register_address);
  // A pointer and a length rather than a span: the span cost 50 bytes of flash here.
  for (uint_fast8_t index{0u}; index < length; index++) {
    buffer[index + 1u] = values[index];  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  }

  return Twi::GetInstance().Write(DS3231_I2C_ADDR,
                                  utl::span<utl::byte const>{buffer.data(), length + 1u});
}

/*
 * Asks the chip whether it lost track of the time: RealTimeClockError::kOscillatorStopped if
 * what it counted is not to be used, or the bus's error if it cannot be asked. The flag is set
 * by the chip itself whenever its oscillator was not running - a first power-up, or a battery
 * that ran out - and it stays set until somebody clears it.
 */
utl::Status DS3231::CheckOscillatorRunning() {
  utl::byte status{};

  return ReadRegisters(kRegStatus, utl::span<utl::byte>{&status, 1u})
      .AndThen([&status]() -> utl::Status {
        if ((status & kStatusOscillatorStoppedMask) != utl::byte{}) {
          return RealTimeClockError::kOscillatorStopped;
        }
        return utl::Status::Ok();
      });
}

utl::Status DS3231::ClearOscillatorStopped() {
  utl::byte status{};

  return ReadRegisters(kRegStatus, utl::span<utl::byte>{&status, 1u}).AndThen([&status] {
    status &= ~kStatusOscillatorStoppedMask;
    return WriteRegisters(kRegStatus, &status, 1u);
  });
}

void DS3231::ReadTemperature() {
  utl::array<utl::byte, kTemperatureNumberOfBytes> registers{};

  if (ReadRegisters(kRegTemperatureMsb, registers).IsOk()) {
    temperature_ = ToTenths(utl::to_integer<int8_t>(registers[0u]), registers[1u]);
    temperature_valid_ = true;
  }
}

void DS3231::Task() {
  StartBus();
  ReadTemperature();
}

/*
 * Instance methods, though some of them read no member: they are the interface the
 * firmware core calls through GetInstance(), and every backend - the simulator's
 * stand-ins included - offers it that way. Whether this backend's implementation
 * happens to need a member is its own detail, and answering the check would carry
 * that detail into the interface.
 */
// NOLINTBEGIN(readability-convert-member-functions-to-static)
utl::Status DS3231::GetDateTime(ClockDateTime& date_time) {
  StartBus();

  utl::array<utl::byte, kDateTimeNumberOfBytes> registers{};
  utl::Status const status{CheckOscillatorRunning().AndThen(
      [&registers] { return ReadRegisters(kRegSeconds, registers); })};
  if (!status.IsOk()) {
    return status;
  }

  return ToDateTime(registers, date_time);
}

utl::Status DS3231::SetDateTime(ClockDateTime const& date_time) {
  utl::array<utl::byte, kDateTimeNumberOfBytes> registers{};

  registers[kRegisterSeconds] = ToBcd(date_time.GetTimeSecond());
  registers[kRegisterMinutes] = ToBcd(date_time.GetTimeMinute());
  registers[kRegisterHours] = ToBcd(date_time.GetTimeHour());
  registers[kRegisterWeekday] =
      ToBcd(static_cast<uint8_t>(utl::to_underlying(date_time.GetDateWeekday()) + kWeekdayOffset));
  registers[kRegisterDay] = ToBcd(date_time.GetDateDay());
  registers[kRegisterMonth] = ToBcd(date_time.GetDateMonth());
  registers[kRegisterYear] = ToBcd(static_cast<uint8_t>(date_time.GetDateYear() - kYearOfCentury));

  StartBus();
  return WriteRegisters(kRegSeconds, registers.data(), kDateTimeNumberOfBytes)
      .AndThen(ClearOscillatorStopped);
}
// NOLINTEND(readability-convert-member-functions-to-static)
