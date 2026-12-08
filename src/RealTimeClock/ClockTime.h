// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief A time of day: hour, minute and second.
 */

#ifndef WORDCLOCK_SRC_REALTIMECLOCK_CLOCKTIME_H_
#define WORDCLOCK_SRC_REALTIMECLOCK_CLOCKTIME_H_

#include <stdint.h>

#include "RealTimeClockError.h"
#include "utl/status.h"

/*!
 * \brief A time of day: hour, minute and second.
 *
 * A new time is 0:00:00. Each setter takes a value in range only, an hour from 0 to 23 and a
 * minute or a second from 0 to 59, and otherwise leaves its field as it was.
 */
class ClockTime {
 public:
  /*! \brief An hour of the day, 0 to 23. */
  using HourType = uint8_t;
  /*! \brief A minute of the hour, 0 to 59. */
  using MinuteType = uint8_t;
  /*! \brief A second of the minute, 0 to 59. */
  using SecondType = uint8_t;

 private:
  HourType hour_{0u};
  MinuteType minute_{0u};
  SecondType second_{0u};

  static constexpr HourType kHourMinValue{0u};
  static constexpr HourType kHourMaxValue{23u};
  static constexpr MinuteType kMinuteMinValue{0u};
  static constexpr MinuteType kMinuteMaxValue{59u};
  static constexpr SecondType kSecondMinValue{0u};
  static constexpr SecondType kSecondMaxValue{59u};

 public:
  /*! \brief Makes the time 0:00:00. */
  constexpr ClockTime() = default;

  /*!
   * \brief Makes the time `hour`:`minute`:`second`.
   *
   * A value out of range leaves its field as a new time has it; the others are taken all the
   * same.
   *
   * \param[in] hour The hour, 0 to 23.
   * \param[in] minute The minute, 0 to 59.
   * \param[in] second The second, 0 to 59.
   */
  constexpr ClockTime(HourType hour, MinuteType minute, SecondType second) {
    SetHour(hour);
    SetMinute(minute);
    SetSecond(second);
  }

  /*! \brief Returns the hour, 0 to 23. */
  [[nodiscard]] HourType GetHour() const { return hour_; }

  /*! \brief Returns the minute, 0 to 59. */
  [[nodiscard]] MinuteType GetMinute() const { return minute_; }

  /*! \brief Returns the second, 0 to 59. */
  [[nodiscard]] SecondType GetSecond() const { return second_; }

  /*!
   * \brief Sets the hour.
   *
   * \param[in] hour The hour, 0 to 23.
   * \return Ok, or RealTimeClockError::kInvalidTime if `hour` is above 23; the hour is then left as
   *         it was.
   */
  constexpr utl::Status SetHour(HourType hour) {
    if (!IsHourValid(hour)) {
      return RealTimeClockError::kInvalidTime;
    }
    hour_ = hour;
    return utl::Status::Ok();
  }

  /*!
   * \brief Sets the minute.
   *
   * \param[in] minute The minute, 0 to 59.
   * \return Ok, or RealTimeClockError::kInvalidTime if `minute` is above 59; the minute is then
   *         left as it was.
   */
  constexpr utl::Status SetMinute(MinuteType minute) {
    if (!IsMinuteValid(minute)) {
      return RealTimeClockError::kInvalidTime;
    }
    minute_ = minute;
    return utl::Status::Ok();
  }

  /*!
   * \brief Sets the second.
   *
   * \param[in] second The second, 0 to 59.
   * \return Ok, or RealTimeClockError::kInvalidTime if `second` is above 59; the second is then
   *         left as it was.
   */
  constexpr utl::Status SetSecond(SecondType second) {
    if (!IsSecondValid(second)) {
      return RealTimeClockError::kInvalidTime;
    }
    second_ = second;
    return utl::Status::Ok();
  }

  /*!
   * \brief Returns whether `hour` is an hour of the day.
   *
   * \param[in] hour The hour to check.
   * \return True if `hour` lies from 0 to 23.
   */
  static constexpr bool IsHourValid(HourType hour) {
    return (hour >= kHourMinValue) && (hour <= kHourMaxValue);
  }

  /*!
   * \brief Returns whether `minute` is a minute of the hour.
   *
   * \param[in] minute The minute to check.
   * \return True if `minute` lies from 0 to 59.
   */
  static constexpr bool IsMinuteValid(MinuteType minute) {
    return (minute >= kMinuteMinValue) && (minute <= kMinuteMaxValue);
  }

  /*!
   * \brief Returns whether `second` is a second of the minute.
   *
   * \param[in] second The second to check.
   * \return True if `second` lies from 0 to 59.
   */
  static constexpr bool IsSecondValid(SecondType second) {
    return (second >= kSecondMinValue) && (second <= kSecondMaxValue);
  }

  /*!
   * \brief Returns whether `hour`, `minute` and `second` make a time of day.
   *
   * \param[in] hour The hour to check.
   * \param[in] minute The minute to check.
   * \param[in] second The second to check.
   * \return True if each of them lies in its range.
   */
  static constexpr bool IsTimeValid(HourType hour, MinuteType minute, SecondType second) {
    return IsHourValid(hour) && IsMinuteValid(minute) && IsSecondValid(second);
  }
};

#endif  // WORDCLOCK_SRC_REALTIMECLOCK_CLOCKTIME_H_
