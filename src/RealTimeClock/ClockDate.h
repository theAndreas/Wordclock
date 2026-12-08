// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief A calendar date: year, month and day, with its weekday.
 */

#ifndef WORDCLOCK_SRC_REALTIMECLOCK_CLOCKDATE_H_
#define WORDCLOCK_SRC_REALTIMECLOCK_CLOCKDATE_H_

#include <stdint.h>

#include "Arduino.h"
#include "RealTimeClockError.h"
#include "utl/status.h"

/*!
 * \brief A calendar date: year, month and day, with its weekday.
 *
 * A new date is 1 January 2000. Each setter takes a value in range only, a year from 2000 to
 * 2099, a month from 1 to 12 and a day from 1 to 31, and otherwise leaves its field as it was.
 * The day is not checked against the month, so 31 February is taken.
 */
class ClockDate {
 public:
  /*! \brief A day of the week, from Sunday as 0 to Saturday as 6. */
  enum class WeekdayType : uint8_t {
    kSunday = 0u, /*!< Sunday. */
    kMonday,      /*!< Monday. */
    kTuesday,     /*!< Tuesday. */
    kWednesday,   /*!< Wednesday. */
    kThursday,    /*!< Thursday. */
    kFriday,      /*!< Friday. */
    kSaturday,    /*!< Saturday. */
  };

  /*! \brief A month of the year, from January as 1 to December as 12. */
  enum class MonthEnumType : uint8_t {
    kJanuary = 1u, /*!< January. */
    kFebruary,     /*!< February. */
    kMarch,        /*!< March. */
    kApril,        /*!< April. */
    kMay,          /*!< May. */
    kJune,         /*!< June. */
    kJuly,         /*!< July. */
    kAugust,       /*!< August. */
    kSeptember,    /*!< September. */
    kOctober,      /*!< October. */
    kNovember,     /*!< November. */
    kDezember      /*!< December. */
  };

  /*! \brief A year, in full, 2000 to 2099. */
  using YearType = uint16_t;
  /*! \brief A month, 1 for January to 12 for December. */
  using MonthType = uint8_t;
  /*! \brief A day of the month, 1 to 31. */
  using DayType = uint8_t;
  /*! \brief A day in the Rata Die count, in which 1 January of the year 1 is day 1. */
  using RataDieDayType = uint32_t;

 private:
  YearType year_{kYearMinValue};
  MonthType month_{kMonthMinValue};
  DayType day_{kDayMinValue};

  static constexpr YearType kYearMinValue{2000u};
  static constexpr YearType kYearMaxValue{2099u};
  static constexpr MonthType kMonthMinValue{1u};
  static constexpr MonthType kMonthMaxValue{12u};
  static constexpr DayType kDayMinValue{1u};
  static constexpr DayType kDayMaxValue{31u};

  // The calendar's own numbers, which the formulas below count in.
  static constexpr uint8_t kDaysPerWeek{7u};
  static constexpr uint16_t kDaysPerYear{365u};
  static constexpr YearType kYearsPerCentury{100u};
  static constexpr YearType kYearsPerGregorianCycle{400u};

  /*
   * Keith and Craver's formula, as it is usually written:
   * (d += m < 3 ? y-- : y - 2, 23*m/9 + d + 4 + y/4 - y/100 + y/400) % 7.
   * Here the day and the year are added in a uint16_t. Added to the day itself, a byte, the
   * sum wrapped, and from 31 January 2017 on most dates came out on the wrong weekday.
   */
  static constexpr uint8_t GetWeekday(YearType year, MonthType month, DayType day) {
    bool const is_before_march{month < 3u};
    uint16_t const day_and_year{
        static_cast<uint16_t>(day + (is_before_march ? year : (year - 2u)))};
    YearType const counted_year{is_before_march ? static_cast<YearType>(year - 1u) : year};

    // 23 / 9 is the formula's own: it spreads the lengths of the months over the year.
    // NOLINTBEGIN(readability-magic-numbers)
    return static_cast<uint8_t>(((23u * month / 9u) + day_and_year + 4u + (counted_year / 4u) -
                                 (counted_year / kYearsPerCentury) +
                                 (counted_year / kYearsPerGregorianCycle)) %
                                kDaysPerWeek);
    // NOLINTEND(readability-magic-numbers)
  }

 public:
  /*! \brief Makes the date 1 January 2000. */
  constexpr ClockDate() = default;

  /*!
   * \brief Makes the date `day` of `month` of `year`.
   *
   * A value out of range leaves its field as a new date has it; the others are taken all the
   * same.
   *
   * \param[in] year The year, 2000 to 2099.
   * \param[in] month The month, 1 to 12.
   * \param[in] day The day of the month, 1 to 31.
   */
  constexpr ClockDate(YearType year, MonthType month, DayType day) {
    SetYear(year);
    SetMonth(month);
    SetDay(day);
  }

  /*! \brief Returns the year, 2000 to 2099. */
  [[nodiscard]] YearType GetYear() const { return year_; }

  /*! \brief Returns the month, 1 to 12. */
  [[nodiscard]] MonthType GetMonth() const { return month_; }

  /*! \brief Returns the month as a MonthEnumType. */
  [[nodiscard]] MonthEnumType GetMonthEnum() const { return static_cast<MonthEnumType>(month_); }

  /*! \brief Returns the day of the month, 1 to 31. */
  [[nodiscard]] DayType GetDay() const { return day_; }

  /*!
   * \brief Returns the weekday of the date.
   *
   * \return The weekday.
   */
  [[nodiscard]] WeekdayType GetWeekday() const {
    return static_cast<WeekdayType>(GetWeekday(year_, month_, day_));
  }

  /*!
   * \brief Sets the year.
   *
   * \param[in] year The year, 2000 to 2099.
   * \return Ok, or RealTimeClockError::kInvalidDate if `year` lies below 2000 or above 2099; the
   *         year is then left as it was.
   */
  constexpr utl::Status SetYear(YearType year) {
    if (!IsYearValid(year)) {
      return RealTimeClockError::kInvalidDate;
    }
    year_ = year;
    return utl::Status::Ok();
  }

  /*!
   * \brief Sets the month.
   *
   * \param[in] month The month, 1 to 12.
   * \return Ok, or RealTimeClockError::kInvalidDate if `month` is 0 or above 12; the month is then
   *         left as it was.
   */
  constexpr utl::Status SetMonth(MonthType month) {
    if (!IsMonthValid(month)) {
      return RealTimeClockError::kInvalidDate;
    }
    month_ = month;
    return utl::Status::Ok();
  }

  /*!
   * \brief Sets the day of the month.
   *
   * The day is checked against 31, not against the days of the month.
   *
   * \param[in] day The day, 1 to 31.
   * \return Ok, or RealTimeClockError::kInvalidDate if `day` is 0 or above 31; the day is then left
   *         as it was.
   */
  constexpr utl::Status SetDay(DayType day) {
    if (!IsDayValid(day)) {
      return RealTimeClockError::kInvalidDate;
    }
    day_ = day;
    return utl::Status::Ok();
  }

  /*!
   * \brief Returns whether `year` is a year the date takes.
   *
   * \param[in] year The year to check.
   * \return True if `year` lies from 2000 to 2099.
   */
  static constexpr bool IsYearValid(YearType year) {
    return (year >= kYearMinValue) && (year <= kYearMaxValue);
  }

  /*!
   * \brief Returns whether `month` is a month of the year.
   *
   * \param[in] month The month to check.
   * \return True if `month` lies from 1 to 12.
   */
  static constexpr bool IsMonthValid(MonthType month) {
    return (month >= kMonthMinValue) && (month <= kMonthMaxValue);
  }

  /*!
   * \brief Returns whether `day` is a day the date takes.
   *
   * \param[in] day The day to check.
   * \return True if `day` lies from 1 to 31, whatever the month.
   */
  static constexpr bool IsDayValid(DayType day) {
    return (day >= kDayMinValue) && (day <= kDayMaxValue);
  }

  /*!
   * \brief Returns whether `year`, `month` and `day` make a date the date takes.
   *
   * \param[in] year The year to check.
   * \param[in] month The month to check.
   * \param[in] day The day to check, against 31 as SetDay() does.
   * \return True if each of them lies in its range.
   */
  static constexpr bool IsDateValid(YearType year, MonthType month, DayType day) {
    return IsYearValid(year) && IsMonthValid(month) && IsDayValid(day);
  }

  /*!
   * \brief Returns the day of `year`, `month` and `day` in the Rata Die count.
   *
   * The difference of two such days is the number of days between the dates. The date is not
   * checked.
   *
   * \param[in] year The year, in full.
   * \param[in] month The month, 1 to 12.
   * \param[in] day The day of the month.
   * \return The day in the Rata Die count, 1 for 1 January of the year 1.
   */
  static constexpr RataDieDayType GetRataDieDay(YearType year, MonthType month, DayType day) {
    // January and February count as the 13th and 14th month of the year before.
    if (month < 3u) {
      year--;
      month += kMonthMaxValue;
    }
    /*
     * (153 * month - 457) / 5 is the days of the months from March up to `month`, the lengths
     * spread as 23 / 9 spreads them above, and 306 the days from 1 March back to 1 January.
     */
    // NOLINTBEGIN(readability-magic-numbers)
    return (static_cast<RataDieDayType>(kDaysPerYear) * year) + (year / 4u) -
           (year / kYearsPerCentury) + (year / kYearsPerGregorianCycle) +
           (((153u * month) - 457u) / 5u) + day - 306u;
    // NOLINTEND(readability-magic-numbers)
  }

  /*!
   * \brief Returns the number of days between this date and `day` of `month` of `year`.
   *
   * It counts in either direction: a date before this one gives as many days as one after it.
   * The given date is not checked.
   *
   * \param[in] year The year, in full.
   * \param[in] month The month, 1 to 12.
   * \param[in] day The day of the month.
   * \return The days between the two dates, 0 for the same date.
   */
  [[nodiscard]] RataDieDayType GetPassedDays(YearType year, MonthType month, DayType day) const {
    RataDieDayType const requested_day{GetRataDieDay(year, month, day)};
    RataDieDayType const current_day{GetRataDieDay(year_, month_, day_)};
    return (requested_day >= current_day) ? (requested_day - current_day)
                                          : (current_day - requested_day);
  }

  /*!
   * \brief Returns the number of days of `month` in `year`.
   *
   * Every year divisible by 4 counts as a leap year, which is right for the years from 2000 to
   * 2099.
   *
   * \param[in] month The month, 1 to 12.
   * \param[in] year The year, in full.
   * \return 28 to 31, or 0 if `month` is not a month from 1 to 12.
   */
  static constexpr DayType GetDaysOfMonth(MonthType month, YearType year) {
    // The months by their numbers, and their lengths, which no name would say better.
    // NOLINTBEGIN(readability-magic-numbers)
    switch (month) {
      case 4u:
      case 6u:
      case 9u:
      case 11u:
        return 30u;
      case 2u:
        return ((year % 4u) == 0u) ? 29u : 28u;
      case 1u:
      case 3u:
      case 5u:
      case 7u:
      case 8u:
      case 10u:
      case 12u:
        return 31u;
      default:
        return 0u;
    }
    // NOLINTEND(readability-magic-numbers)
  }
};

#endif  // WORDCLOCK_SRC_REALTIMECLOCK_CLOCKDATE_H_
