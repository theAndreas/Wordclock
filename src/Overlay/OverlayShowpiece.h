// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The overlay that shows a showpiece, as the fireworks.
 */

#ifndef WORDCLOCK_SRC_OVERLAY_OVERLAYSHOWPIECE_H_
#define WORDCLOCK_SRC_OVERLAY_OVERLAYSHOWPIECE_H_

#include <stdint.h>

#include "Overlay.h"
#include "OverlayError.h"
#include "Showpiece.h"
#include "utl/status.h"

/*!
 * \brief The showpiece overlay: shows a piece of Showpiece over the clock at one time of the day.
 *
 * It departs from Overlay in when it starts: not by the period, but in the minute of its hour,
 * SetHour(), and its minute, SetMinute(), once a day, on the days that the month, the day and the
 * valid-in-days allow. It starts at the first second of that minute in which it is asked, which
 * is second 0 on most clocks: one that reads its time from a chip now and then passes over a
 * second, and an overlay that starts once a year must not miss it for that. While another overlay
 * shows, it starts once that has ended, if the minute has not passed. A clock switched on within
 * the minute does not start it, and so one that has not been set, which stands at midnight on
 * 1 January, does not either.
 *
 * A new clock has it switched on, with the fireworks, for 1 January at 0:00, an endurance of a
 * minute and a speed of some eight steps a second. The speed is the one of the piece, and the
 * period and the font of Overlay are not used.
 */
class OverlayShowpiece : public Overlay<OverlayShowpiece> {
 private:
  friend Overlay<OverlayShowpiece>;

  // What a new clock has in place of Overlay's own: the fireworks at the turn of the year.
  static constexpr SecondType kEnduranceInSecondsInitValue{60u};
  static constexpr MonthType kMonthInitValue{1u};
  static constexpr DayType kDayInitValue{1u};
  static constexpr uint8_t kSpeedInitValue{244u};
  static constexpr bool kIsActiveInitValue{true};
  static constexpr HourType kHourInitValue{0u};
  static constexpr MinuteType kMinuteInitValue{0u};
  static constexpr Showpiece::PieceType kPieceInitValue{Showpiece::PieceType::kFireworks};

  HourType hour_{kHourInitValue};
  MinuteType minute_{kMinuteInitValue};
  Showpiece::PieceType piece_{kPieceInitValue};
  // Whether this minute has had its start. True at first, for the clock switched on in it.
  bool has_started_{true};

  [[nodiscard]] bool IsItsMinute(ClockTime current_time) const {
    return (current_time.GetHour() == hour_) && (current_time.GetMinute() == minute_);
  }

  // A start by hand counts for the minute only within it: one shortly before must not cost it.
  void SetStateToShow(ClockDate /*current_date*/, ClockTime current_time) {
    has_started_ = IsItsMinute(current_time);
    Showpiece::GetInstance().Start(piece_);
  }
  static void SetStateToIdle(ClockDate /*current_date*/, ClockTime /*current_time*/) {
    Showpiece::GetInstance().Stop();
  }

  bool IsStartTime(ClockTime current_time) {
    bool const is_its_minute{IsItsMinute(current_time)};
    if (!is_its_minute) {
      has_started_ = false;
    }
    return is_its_minute && !has_started_;
  }

  static void SetOutputTaskCycle(uint8_t cycle) { Showpiece::GetInstance().SetTaskCycle(cycle); }

  // A piece goes on by itself until it is stopped.
  static void KeepShowing() {}

  // It needs nothing that a clock could lack.
  static bool IsReady() { return true; }

  void ResetOwnToDefaults() {
    hour_ = kHourInitValue;
    minute_ = kMinuteInitValue;
    piece_ = kPieceInitValue;
    has_started_ = true;
  }

 public:
  /*! \brief Makes the showpiece overlay with the settings of a new clock, switched on. */
  constexpr OverlayShowpiece() = default;

  /*! \brief Returns the hour the overlay starts in, 0 to 23. */
  [[nodiscard]] HourType GetHour() const { return hour_; }

  /*! \brief Returns the minute the overlay starts in, 0 to 59. */
  [[nodiscard]] MinuteType GetMinute() const { return minute_; }

  /*! \brief Returns the piece the overlay shows. */
  [[nodiscard]] Showpiece::PieceType GetPiece() const { return piece_; }

  /*!
   * \brief Sets the piece the overlay shows, from its next start on.
   *
   * \param[in] piece The piece.
   * \return Ok, or OverlayError::kInvalidPiece if `piece` is none; the piece is then left as it
   *         was.
   */
  utl::Status SetPiece(Showpiece::PieceType piece) {
    if (!Showpiece::IsPieceValid(piece)) {
      return OverlayError::kInvalidPiece;
    }
    piece_ = piece;
    return utl::Status::Ok();
  }

  /*!
   * \brief Sets the hour the overlay starts in.
   *
   * \param[in] hour The hour, 0 to 23.
   * \return Ok, or OverlayError::kInvalidTime if `hour` is above 23; the hour is then left as it
   *         was.
   */
  utl::Status SetHour(HourType hour) {
    if (!ClockTime::IsHourValid(hour)) {
      return OverlayError::kInvalidTime;
    }
    hour_ = hour;
    return utl::Status::Ok();
  }

  /*!
   * \brief Sets the minute the overlay starts in.
   *
   * \param[in] minute The minute, 0 to 59.
   * \return Ok, or OverlayError::kInvalidTime if `minute` is above 59; the minute is then left as
   *         it was.
   */
  utl::Status SetMinute(MinuteType minute) {
    if (!ClockTime::IsMinuteValid(minute)) {
      return OverlayError::kInvalidTime;
    }
    minute_ = minute;
    return utl::Status::Ok();
  }
};

#endif  // WORDCLOCK_SRC_OVERLAY_OVERLAYSHOWPIECE_H_
