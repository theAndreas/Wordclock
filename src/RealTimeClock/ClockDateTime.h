// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief A date and a time of day together.
 */

#ifndef WORDCLOCK_SRC_REALTIMECLOCK_CLOCKDATETIME_H_
#define WORDCLOCK_SRC_REALTIMECLOCK_CLOCKDATETIME_H_

#include "ClockDate.h"
#include "ClockTime.h"
#include "utl/status.h"

/*!
 * \brief A date and a time of day together.
 *
 * A new one is 1 January 2000, 0:00:00. It keeps a ClockTime and a ClockDate, and each setter
 * checks its field as they do.
 */
class ClockDateTime {
 public:
  /*! \brief An hour of the day, as ClockTime counts it. */
  using HourType = ClockTime::HourType;
  /*! \brief A minute of the hour, as ClockTime counts it. */
  using MinuteType = ClockTime::MinuteType;
  /*! \brief A second of the minute, as ClockTime counts it. */
  using SecondType = ClockTime::SecondType;

  /*! \brief A year, as ClockDate counts it. */
  using YearType = ClockDate::YearType;
  /*! \brief A month, as ClockDate counts it. */
  using MonthType = ClockDate::MonthType;
  /*! \brief A day of the month, as ClockDate counts it. */
  using DayType = ClockDate::DayType;
  /*! \brief A day of the week, as ClockDate counts it. */
  using WeekdayType = ClockDate::WeekdayType;

 private:
  ClockTime time_;
  ClockDate date_;

 public:
  /*! \brief Makes the date and time 1 January 2000, 0:00:00. */
  constexpr ClockDateTime() = default;

  /*! \brief Returns the time of day. */
  [[nodiscard]] ClockTime GetTime() const { return time_; }

  /*! \copydoc ClockTime::GetHour() */
  [[nodiscard]] HourType GetTimeHour() const { return time_.GetHour(); }

  /*! \copydoc ClockTime::GetMinute() */
  [[nodiscard]] MinuteType GetTimeMinute() const { return time_.GetMinute(); }

  /*! \copydoc ClockTime::GetSecond() */
  [[nodiscard]] SecondType GetTimeSecond() const { return time_.GetSecond(); }

  /*! \brief Returns the date. */
  [[nodiscard]] ClockDate GetDate() const { return date_; }

  /*! \copydoc ClockDate::GetYear() */
  [[nodiscard]] YearType GetDateYear() const { return date_.GetYear(); }

  /*! \copydoc ClockDate::GetMonth() */
  [[nodiscard]] MonthType GetDateMonth() const { return date_.GetMonth(); }

  /*! \copydoc ClockDate::GetDay() */
  [[nodiscard]] DayType GetDateDay() const { return date_.GetDay(); }

  /*! \copydoc ClockDate::GetWeekday() const */
  [[nodiscard]] WeekdayType GetDateWeekday() const { return date_.GetWeekday(); }

  /*!
   * \brief Sets the time of day.
   *
   * \param[in] time The time.
   */
  void SetTime(ClockTime time) { time_ = time; }

  /*! \copydoc ClockTime::SetHour() */
  utl::Status SetTimeHour(HourType hour) { return time_.SetHour(hour); }

  /*! \copydoc ClockTime::SetMinute() */
  utl::Status SetTimeMinute(MinuteType minute) { return time_.SetMinute(minute); }

  /*! \copydoc ClockTime::SetSecond() */
  utl::Status SetTimeSecond(SecondType second) { return time_.SetSecond(second); }

  /*!
   * \brief Sets the date.
   *
   * \param[in] date The date.
   */
  void SetDate(ClockDate date) { date_ = date; }

  /*! \copydoc ClockDate::SetYear() */
  utl::Status SetDateYear(YearType year) { return date_.SetYear(year); }

  /*! \copydoc ClockDate::SetMonth() */
  utl::Status SetDateMonth(MonthType month) { return date_.SetMonth(month); }

  /*! \copydoc ClockDate::SetDay() */
  utl::Status SetDateDay(DayType day) { return date_.SetDay(day); }

  /*! \copydoc ClockDate::GetDaysOfMonth() */
  static DayType GetDaysOfMonth(MonthType month, YearType year) {
    return ClockDate::GetDaysOfMonth(month, year);
  }
};

#endif  // WORDCLOCK_SRC_REALTIMECLOCK_CLOCKDATETIME_H_
