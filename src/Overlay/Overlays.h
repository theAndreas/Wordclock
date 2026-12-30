// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The date, temperature, text and showpiece overlays together, and which of them holds the
 *        display.
 */

#ifndef WORDCLOCK_SRC_OVERLAY_OVERLAYS_H_
#define WORDCLOCK_SRC_OVERLAY_OVERLAYS_H_

#include <stdint.h>

#include "Overlay.h"
#include "utl/status.h"

// The configuration: what a build chooses, which docs/conventions.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
#define OVERLAYS_SUPPORT_DATE 1 /*!< Whether the date overlay is built in. */
/*! \brief Whether the temperature overlay is built in. */
#define OVERLAYS_SUPPORT_TEMPERATURE 1
#define OVERLAYS_SUPPORT_TEXT 1      /*!< Whether the text overlay is built in. */
#define OVERLAYS_SUPPORT_SHOWPIECE 1 /*!< Whether the showpiece overlay is built in. */

/*!
 * \brief The scheduler ticks between two calls of Overlays::Task().
 *
 * Task() acts only when the second of the real-time clock has changed, so the cycle decides how
 * soon after that change it acts, not how often.
 */
#define OVERLAYS_TASK_CYCLE 1u
// NOLINTEND(cppcoreguidelines-macro-usage)

#if OVERLAYS_SUPPORT_DATE
#include "OverlayDate.h"
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
#include "OverlayTemperature.h"
#endif
#if OVERLAYS_SUPPORT_TEXT
#include "OverlayText.h"
#endif
#if OVERLAYS_SUPPORT_SHOWPIECE
#include "OverlayShowpiece.h"
#endif

/*!
 * \brief The overlays facade: holds the date, temperature, text and showpiece overlays, starts them
 *        when they are due and decides which of them holds the display.
 *
 * An overlay that is switched on starts in its period: in every minute of the hour that is a
 * multiple of its period in minutes, minute 0 included, at second 30. Its month and day limit the
 * days it starts on. With neither set, it starts on every day; with a month alone, on every day of
 * that month; with a day alone, on that day of every month; and with both, on that day. With both
 * set, a valid-in-days adds the days up to that many after that day, across the turn of the year as
 * well. The temperature overlay starts only while Temperature has a reading. The showpiece overlay
 * has no period: it starts once a day in the minute of its hour and minute, on the days its month
 * and day leave.
 *
 * Once started, an overlay shifts its text across the display through Text, at its speed and in
 * its font, and starts the text again whenever it has gone through; the showpiece overlay runs
 * a piece of Showpiece instead. It holds the display for its endurance in seconds and goes back to
 * idle on the last second of it: an endurance of 3 started at second 30 ends at second 33.
 * ShowDateNow() and its three siblings start an overlay at once instead of at its period, and
 * Abort() ends the one that shows.
 *
 * Only one overlay holds the display at a time, as one show timer serves them all. When several
 * are due in the same second, the first of date, temperature, text and showpiece, in this order,
 * starts, and the others wait for their next period.
 *
 * Overlays draws nothing itself: Text draws the letters and Showpiece its pieces, and each shows
 * the display in its own task.
 * While an overlay shows, DisplayManager leaves the display to it and starts no animation; once
 * the overlay has ended, DisplayManager draws the current time at once, without an animation.
 *
 * An overlay whose `OVERLAYS_SUPPORT_*` switch is 0 is not built in, and neither are its
 * accessors and its "show now" procedure.
 *
 * An overlay that starts, by its period or now, ends a running animation through
 * Animations::Abort(): both would draw on the same display.
 */
class Overlays {
 public:
  /*!
   * \brief The base of the overlays, Overlay, named for its types: StateType and the date and time
   *        types below come from it.
   *
   * No overlay is of this type; each is an Overlay of its own class.
   */
  using OverlayType = Overlay<Overlays>;
  using MonthType = OverlayType::MonthType;   /*!< A month, as ClockDate counts it. */
  using DayType = OverlayType::DayType;       /*!< A day of the month, or a number of days. */
  using HourType = OverlayType::HourType;     /*!< An hour of the day, as ClockTime counts it. */
  using MinuteType = OverlayType::MinuteType; /*!< A minute, or a number of minutes. */
  using SecondType = OverlayType::SecondType; /*!< A second, or a number of seconds. */
  /*! \brief The state of an overlay, and of the overlays as a whole as GetState() returns it. */
  using StateType = OverlayType::StateType;
  using FontType = OverlayType::FontType; /*!< A font of Text. */

#if OVERLAYS_SUPPORT_TEXT
  /*! \brief The size of the buffer SetTextText() copies into, its terminator included. */
  using LengthType = OverlayText::LengthType;
#endif

  /*!
   * \brief The overlays, one value for each overlay that is built in.
   *
   * An overlay whose `OVERLAYS_SUPPORT_*` switch is 0 has no value here, and the values
   * behind it move down by one.
   */
  enum class OverlayIdType : uint8_t {
#if OVERLAYS_SUPPORT_DATE
    kDate, /*!< The date overlay. */
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
    kTemperature, /*!< The temperature overlay. */
#endif
#if OVERLAYS_SUPPORT_TEXT
    kText, /*!< The text overlay. */
#endif
#if OVERLAYS_SUPPORT_SHOWPIECE
    kShowpiece /*!< The showpiece overlay. */
#endif
  };

 private:
  static constexpr uint8_t kTaskCycle{OVERLAYS_TASK_CYCLE};
  // The seconds the showing overlay has left. One timer for all overlays, which is
  // why only one of them may show at a time.
  SecondType show_timer_in_seconds_{0u};
  // The second Task() last acted on, so that it acts once per second of the clock.
  SecondType last_second_{0u};
#if OVERLAYS_SUPPORT_DATE
  OverlayDate date_;
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
  OverlayTemperature temperature_;
#endif
#if OVERLAYS_SUPPORT_TEXT
  OverlayText text_;
#endif
#if OVERLAYS_SUPPORT_SHOWPIECE
  OverlayShowpiece showpiece_;
#endif

  constexpr Overlays() {}
  ~Overlays() = default;

  [[nodiscard]] bool IsShow() const;
  [[nodiscard]] bool IsIdle() const;

  void TaskIdle(ClockDate date, ClockTime time);
  void TaskShow(ClockDate date, ClockTime time);
  static void AbortAnimation();

  template <typename OverlayClassType>
  utl::Status ShowNow(OverlayClassType& overlay);

 public:
  /*! \brief Returns the one overlays facade. */
  static Overlays& GetInstance() {
    static Overlays singleton_instance;
    return singleton_instance;
  }

  /*! \brief Not copied: GetInstance() hands out the one there is. */
  Overlays(Overlays const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Overlays& operator=(Overlays const&) = delete;

  /*! \brief Returns the scheduler ticks between two calls of Task(), OVERLAYS_TASK_CYCLE. */
  static uint8_t GetTaskCycle() { return kTaskCycle; }

  /*!
   * \brief Returns the state of the overlays as a whole.
   *
   * Showing beats idle beats disabled, so that the one overlay holding the display decides, and
   * an armed one is not hidden behind the others that are switched off.
   *
   * \return StateType::kShow while an overlay shows, StateType::kIdle while none shows and at least
   *         one is switched on, and StateType::kDisabled while all are switched off.
   */
  [[nodiscard]] StateType GetState() const;

#if OVERLAYS_SUPPORT_DATE
  /*! \brief Returns the period of the date overlay, in minutes. */
  [[nodiscard]] MinuteType GetDatePeriodInMinutes() const { return date_.GetPeriodInMinutes(); }

  /*! \brief Returns the endurance of the date overlay, in seconds. */
  [[nodiscard]] SecondType GetDateEnduranceInSeconds() const {
    return date_.GetEnduranceInSeconds();
  }

  /*! \brief Returns the month the date overlay starts in, 0 for every month. */
  [[nodiscard]] MonthType GetDateMonth() const { return date_.GetMonth(); }

  /*! \brief Returns the day of the month the date overlay starts on, 0 for every day. */
  [[nodiscard]] DayType GetDateDay() const { return date_.GetDay(); }

  /*!
   * \brief Returns the text of the date overlay: the date as it wrote it at its last start.
   *
   * It is empty until the overlay has started once.
   */
  [[nodiscard]] char const* GetDateString() const { return date_.GetDateString(); }

  /*! \brief Returns the valid-in-days of the date overlay, 0 for none. */
  [[nodiscard]] DayType GetDateValidInDays() const { return date_.GetValidInDays(); }

  /*! \brief Returns the speed the date overlay shifts its text at, 0 for none. */
  [[nodiscard]] uint8_t GetDateSpeed() const { return date_.GetSpeed(); }

  /*! \brief Returns the font the date overlay draws in. */
  [[nodiscard]] Text::FontType GetDateFont() const { return date_.GetFont(); }

  /*! \brief Returns whether the date overlay is switched on. */
  [[nodiscard]] bool GetDateIsActive() const { return date_.GetIsActive(); }
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
  /*! \brief Returns the period of the temperature overlay, in minutes. */
  [[nodiscard]] MinuteType GetTemperaturePeriodInMinutes() const {
    return temperature_.GetPeriodInMinutes();
  }

  /*! \brief Returns the endurance of the temperature overlay, in seconds. */
  [[nodiscard]] SecondType GetTemperatureEnduranceInSeconds() const {
    return temperature_.GetEnduranceInSeconds();
  }

  /*! \brief Returns the month the temperature overlay starts in, 0 for every month. */
  [[nodiscard]] MonthType GetTemperatureMonth() const { return temperature_.GetMonth(); }

  /*! \brief Returns the day of the month the temperature overlay starts on, 0 for every day. */
  [[nodiscard]] DayType GetTemperatureDay() const { return temperature_.GetDay(); }

  /*! \brief Returns the valid-in-days of the temperature overlay, 0 for none. */
  [[nodiscard]] DayType GetTemperatureValidInDays() const { return temperature_.GetValidInDays(); }

  /*! \brief Returns the speed the temperature overlay shifts its text at, 0 for none. */
  [[nodiscard]] uint8_t GetTemperatureSpeed() const { return temperature_.GetSpeed(); }

  /*! \brief Returns the font the temperature overlay draws in. */
  [[nodiscard]] Text::FontType GetTemperatureFont() const { return temperature_.GetFont(); }

  /*!
   * \brief Returns the text of the temperature overlay: the reading as it took it at its last
   *        start, with the degree sign.
   *
   * It is empty until the overlay has started once. The degree sign is the Latin-1 byte 0xB0
   * the font tables use, which Temperature::GetTemperatureString() leaves out.
   */
  [[nodiscard]] char const* GetTemperatureString() const {
    return temperature_.GetTemperatureString();
  }

  /*! \brief Returns whether the temperature overlay is switched on. */
  [[nodiscard]] bool GetTemperatureIsActive() const { return temperature_.GetIsActive(); }
#endif
#if OVERLAYS_SUPPORT_TEXT
  /*! \brief Returns the period of the text overlay, in minutes. */
  [[nodiscard]] MinuteType GetTextPeriodInMinutes() const { return text_.GetPeriodInMinutes(); }

  /*! \brief Returns the endurance of the text overlay, in seconds. */
  [[nodiscard]] SecondType GetTextEnduranceInSeconds() const {
    return text_.GetEnduranceInSeconds();
  }

  /*! \brief Returns the month the text overlay starts in, 0 for every month. */
  [[nodiscard]] MonthType GetTextMonth() const { return text_.GetMonth(); }

  /*! \brief Returns the day of the month the text overlay starts on, 0 for every day. */
  [[nodiscard]] DayType GetTextDay() const { return text_.GetDay(); }

  /*! \brief Returns the valid-in-days of the text overlay, 0 for none. */
  [[nodiscard]] DayType GetTextValidInDays() const { return text_.GetValidInDays(); }

  /*! \brief Returns the speed the text overlay shifts its text at, 0 for none. */
  [[nodiscard]] uint8_t GetTextSpeed() const { return text_.GetSpeed(); }

  /*! \brief Returns the font the text overlay draws in. */
  [[nodiscard]] Text::FontType GetTextFont() const { return text_.GetFont(); }

  /*! \brief Returns whether the text overlay is switched on. */
  [[nodiscard]] bool GetTextIsActive() const { return text_.GetIsActive(); }

  /*! \brief Returns the text the text overlay shows, empty until one is set. */
  [[nodiscard]] char const* GetTextText() const { return text_.GetText(); }
#endif
#if OVERLAYS_SUPPORT_SHOWPIECE
  /*! \brief Returns the endurance of the showpiece overlay, in seconds. */
  [[nodiscard]] SecondType GetShowpieceEnduranceInSeconds() const {
    return showpiece_.GetEnduranceInSeconds();
  }

  /*! \brief Returns the month the showpiece overlay starts in, 0 for every month. */
  [[nodiscard]] MonthType GetShowpieceMonth() const { return showpiece_.GetMonth(); }

  /*! \brief Returns the day of the month the showpiece overlay starts on, 0 for every day. */
  [[nodiscard]] DayType GetShowpieceDay() const { return showpiece_.GetDay(); }

  /*! \brief Returns the valid-in-days of the showpiece overlay, 0 for none. */
  [[nodiscard]] DayType GetShowpieceValidInDays() const { return showpiece_.GetValidInDays(); }

  /*! \brief Returns the hour the showpiece overlay starts in, 0 to 23. */
  [[nodiscard]] HourType GetShowpieceHour() const { return showpiece_.GetHour(); }

  /*! \brief Returns the minute the showpiece overlay starts in, 0 to 59. */
  [[nodiscard]] MinuteType GetShowpieceMinute() const { return showpiece_.GetMinute(); }

  /*! \brief Returns the speed of the showpiece, 0 for one that stands. */
  [[nodiscard]] uint8_t GetShowpieceSpeed() const { return showpiece_.GetSpeed(); }

  /*! \brief Returns the piece the showpiece overlay shows. */
  [[nodiscard]] Showpiece::PieceType GetShowpiecePiece() const { return showpiece_.GetPiece(); }

  /*! \brief Returns whether the showpiece overlay is switched on. */
  [[nodiscard]] bool GetShowpieceIsActive() const { return showpiece_.GetIsActive(); }
#endif

#if OVERLAYS_SUPPORT_DATE
  /*!
   * \brief Sets the period of the date overlay: it starts in every minute of the hour that is a
   *        multiple of `period_in_minutes`.
   *
   * \param[in] period_in_minutes The period in minutes; 60 or more starts it at minute 0 only.
   * \return Ok, or OverlayError::kInvalidPeriod if `period_in_minutes` is 0; the period is then
   *         left as it was.
   */
  utl::Status SetDatePeriodInMinutes(MinuteType period_in_minutes) {
    return date_.SetPeriodInMinutes(period_in_minutes);
  }

  /*!
   * \brief Sets the endurance of the date overlay: the seconds it holds the display for.
   *
   * A date overlay that shows keeps the endurance it started with.
   *
   * \param[in] endurance_in_seconds The endurance in seconds.
   * \return Ok, or OverlayError::kInvalidEndurance if `endurance_in_seconds` is 0; the endurance is
   *         then left as it was.
   */
  utl::Status SetDateEnduranceInSeconds(SecondType endurance_in_seconds) {
    return date_.SetEnduranceInSeconds(endurance_in_seconds);
  }

  /*!
   * \brief Sets the month the date overlay starts in.
   *
   * \param[in] month The month, 1 to 12, or 0 for every month; it is not checked.
   */
  void SetDateMonth(MonthType month) { date_.SetMonth(month); }

  /*!
   * \brief Sets the day of the month the date overlay starts on.
   *
   * \param[in] day The day, 1 to 31, or 0 for every day; it is not checked.
   */
  void SetDateDay(DayType day) { date_.SetDay(day); }

  /*!
   * \brief Sets the valid-in-days of the date overlay: the days after its day and month it starts
   *        on as well, when both are set.
   *
   * \param[in] valid_in_days The number of days, 0 for the day alone.
   */
  void SetDateValidInDays(DayType valid_in_days) { date_.SetValidInDays(valid_in_days); }

  /*!
   * \brief Sets the speed the date overlay shifts its text at.
   *
   * It takes effect at the next start, which sets the task cycle of Text through
   * Scheduler::ConvertSpeedToTaskCycle().
   *
   * \param[in] speed The speed, 255 for the fastest and 1 for the slowest; 0 stops the text, while
   *                  the overlay still holds the display for its endurance.
   */
  void SetDateSpeed(uint8_t speed) { date_.SetSpeed(speed); }

  /*!
   * \brief Sets the font the date overlay draws in.
   *
   * It takes effect the next time the overlay starts its text. A font that is not built in is
   * taken, and draws nothing.
   *
   * \param[in] font The font.
   * \return Ok, or OverlayError::kInvalidFont if `font` is not a font of Text::FontType,
   *         Text::IsFontValid(); the font is then left as it was.
   */
  utl::Status SetDateFont(FontType font) { return date_.SetFont(font); }

  /*!
   * \brief Switches the date overlay on or off.
   *
   * Switching on an overlay that is on leaves it as it is. Switching off ends a show at once.
   *
   * \param[in] is_active True to switch it on, false to switch it off.
   */
  void SetDateIsActive(bool is_active) { date_.SetIsActive(is_active); }
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
  /*!
   * \brief Sets the period of the temperature overlay: it starts in every minute of the hour that
   *        is a multiple of `period_in_minutes`.
   *
   * \param[in] period_in_minutes The period in minutes; 60 or more starts it at minute 0 only.
   * \return Ok, or OverlayError::kInvalidPeriod if `period_in_minutes` is 0; the period is then
   *         left as it was.
   */
  utl::Status SetTemperaturePeriodInMinutes(MinuteType period_in_minutes) {
    return temperature_.SetPeriodInMinutes(period_in_minutes);
  }

  /*!
   * \brief Sets the endurance of the temperature overlay: the seconds it holds the display for.
   *
   * A temperature overlay that shows keeps the endurance it started with.
   *
   * \param[in] endurance_in_seconds The endurance in seconds.
   * \return Ok, or OverlayError::kInvalidEndurance if `endurance_in_seconds` is 0; the endurance is
   *         then left as it was.
   */
  utl::Status SetTemperatureEnduranceInSeconds(SecondType endurance_in_seconds) {
    return temperature_.SetEnduranceInSeconds(endurance_in_seconds);
  }

  /*!
   * \brief Sets the month the temperature overlay starts in.
   *
   * \param[in] month The month, 1 to 12, or 0 for every month; it is not checked.
   */
  void SetTemperatureMonth(MonthType month) { temperature_.SetMonth(month); }

  /*!
   * \brief Sets the day of the month the temperature overlay starts on.
   *
   * \param[in] day The day, 1 to 31, or 0 for every day; it is not checked.
   */
  void SetTemperatureDay(DayType day) { temperature_.SetDay(day); }

  /*!
   * \brief Sets the valid-in-days of the temperature overlay: the days after its day and month it
   *        starts on as well, when both are set.
   *
   * \param[in] valid_in_days The number of days, 0 for the day alone.
   */
  void SetTemperatureValidInDays(DayType valid_in_days) {
    temperature_.SetValidInDays(valid_in_days);
  }

  /*!
   * \brief Sets the speed the temperature overlay shifts its text at.
   *
   * It takes effect at the next start, which sets the task cycle of Text through
   * Scheduler::ConvertSpeedToTaskCycle().
   *
   * \param[in] speed The speed, 255 for the fastest and 1 for the slowest; 0 stops the text, while
   *                  the overlay still holds the display for its endurance.
   */
  void SetTemperatureSpeed(uint8_t speed) { temperature_.SetSpeed(speed); }

  /*!
   * \brief Sets the font the temperature overlay draws in.
   *
   * It takes effect the next time the overlay starts its text. A font that is not built in is
   * taken, and draws nothing.
   *
   * \param[in] font The font.
   * \return Ok, or OverlayError::kInvalidFont if `font` is not a font of Text::FontType,
   *         Text::IsFontValid(); the font is then left as it was.
   */
  utl::Status SetTemperatureFont(FontType font) { return temperature_.SetFont(font); }

  /*!
   * \brief Switches the temperature overlay on or off.
   *
   * Switching on an overlay that is on leaves it as it is. Switching off ends a show at once.
   *
   * \param[in] is_active True to switch it on, false to switch it off.
   */
  void SetTemperatureIsActive(bool is_active) { temperature_.SetIsActive(is_active); }
#endif
#if OVERLAYS_SUPPORT_TEXT
  /*!
   * \brief Sets the period of the text overlay: it starts in every minute of the hour that is a
   *        multiple of `period_in_minutes`.
   *
   * \param[in] period_in_minutes The period in minutes; 60 or more starts it at minute 0 only.
   * \return Ok, or OverlayError::kInvalidPeriod if `period_in_minutes` is 0; the period is then
   *         left as it was.
   */
  utl::Status SetTextPeriodInMinutes(MinuteType period_in_minutes) {
    return text_.SetPeriodInMinutes(period_in_minutes);
  }

  /*!
   * \brief Sets the endurance of the text overlay: the seconds it holds the display for.
   *
   * A text overlay that shows keeps the endurance it started with.
   *
   * \param[in] endurance_in_seconds The endurance in seconds.
   * \return Ok, or OverlayError::kInvalidEndurance if `endurance_in_seconds` is 0; the endurance is
   *         then left as it was.
   */
  utl::Status SetTextEnduranceInSeconds(SecondType endurance_in_seconds) {
    return text_.SetEnduranceInSeconds(endurance_in_seconds);
  }

  /*!
   * \brief Sets the month the text overlay starts in.
   *
   * \param[in] month The month, 1 to 12, or 0 for every month; it is not checked.
   */
  void SetTextMonth(MonthType month) { text_.SetMonth(month); }

  /*!
   * \brief Sets the day of the month the text overlay starts on.
   *
   * \param[in] day The day, 1 to 31, or 0 for every day; it is not checked.
   */
  void SetTextDay(DayType day) { text_.SetDay(day); }

  /*!
   * \brief Sets the valid-in-days of the text overlay: the days after its day and month it starts
   *        on as well, when both are set.
   *
   * \param[in] valid_in_days The number of days, 0 for the day alone.
   */
  void SetTextValidInDays(DayType valid_in_days) { text_.SetValidInDays(valid_in_days); }

  /*!
   * \brief Switches the text overlay on or off.
   *
   * Switching on an overlay that is on leaves it as it is. Switching off ends a show at once.
   *
   * \param[in] is_active True to switch it on, false to switch it off.
   */
  void SetTextIsActive(bool is_active) { text_.SetIsActive(is_active); }

  /*!
   * \brief Sets the speed the text overlay shifts its text at.
   *
   * It takes effect at the next start, which sets the task cycle of Text through
   * Scheduler::ConvertSpeedToTaskCycle().
   *
   * \param[in] speed The speed, 255 for the fastest and 1 for the slowest; 0 stops the text, while
   *                  the overlay still holds the display for its endurance.
   */
  void SetTextSpeed(uint8_t speed) { text_.SetSpeed(speed); }

  /*!
   * \brief Sets the font the text overlay draws in.
   *
   * It takes effect the next time the overlay starts its text. A font that is not built in is
   * taken, and draws nothing.
   *
   * \param[in] font The font.
   * \return Ok, or OverlayError::kInvalidFont if `font` is not a font of Text::FontType,
   *         Text::IsFontValid(); the font is then left as it was.
   */
  utl::Status SetTextFont(FontType font) { return text_.SetFont(font); }

  /*!
   * \brief Sets the text the text overlay shows.
   *
   * It copies at most `length` - 1 characters of `text`, up to its terminator, and terminates
   * the copy.
   *
   * \param[in] text The text, terminated.
   * \param[in] length The size of the buffer to fill, its terminator included.
   * \pre `length` is at most OVERLAY_TEXT_TEXT_SIZE; it is not checked, and a larger one writes
   *      past the text of the overlay. A `length` of 0 leaves it as it was.
   */
  void SetTextText(char const* text, LengthType length) { text_.SetText(text, length); }
#endif
#if OVERLAYS_SUPPORT_SHOWPIECE
  /*!
   * \brief Sets the endurance of the showpiece overlay: the seconds it holds the display for.
   *
   * A showpiece overlay that shows keeps the endurance it started with.
   *
   * \param[in] endurance_in_seconds The endurance in seconds.
   * \return Ok, or OverlayError::kInvalidEndurance if `endurance_in_seconds` is 0; the endurance is
   *         then left as it was.
   */
  utl::Status SetShowpieceEnduranceInSeconds(SecondType endurance_in_seconds) {
    return showpiece_.SetEnduranceInSeconds(endurance_in_seconds);
  }

  /*!
   * \brief Sets the month the showpiece overlay starts in.
   *
   * \param[in] month The month, 1 to 12, or 0 for every month; it is not checked.
   */
  void SetShowpieceMonth(MonthType month) { showpiece_.SetMonth(month); }

  /*!
   * \brief Sets the day of the month the showpiece overlay starts on.
   *
   * \param[in] day The day, 1 to 31, or 0 for every day; it is not checked.
   */
  void SetShowpieceDay(DayType day) { showpiece_.SetDay(day); }

  /*!
   * \brief Sets the valid-in-days of the showpiece overlay: the days after its day and month it
   *        starts on as well, when both are set.
   *
   * \param[in] valid_in_days The number of days, 0 for the day alone.
   */
  void SetShowpieceValidInDays(DayType valid_in_days) { showpiece_.SetValidInDays(valid_in_days); }

  /*!
   * \brief Sets the hour the showpiece overlay starts in.
   *
   * \param[in] hour The hour, 0 to 23.
   * \return Ok, or OverlayError::kInvalidTime if `hour` is above 23; the hour is then left as it
   *         was.
   */
  utl::Status SetShowpieceHour(HourType hour) { return showpiece_.SetHour(hour); }

  /*!
   * \brief Sets the minute the showpiece overlay starts in.
   *
   * \param[in] minute The minute, 0 to 59.
   * \return Ok, or OverlayError::kInvalidTime if `minute` is above 59; the minute is then left as
   *         it was.
   */
  utl::Status SetShowpieceMinute(MinuteType minute) { return showpiece_.SetMinute(minute); }

  /*!
   * \brief Sets the speed of the showpiece.
   *
   * It takes effect at the next start, which sets the task cycle of Showpiece through
   * Scheduler::ConvertSpeedToTaskCycle().
   *
   * \param[in] speed The speed, 255 for the fastest and 1 for the slowest; at 0 the piece stands,
   *                  while the overlay still holds the display for its endurance.
   */
  void SetShowpieceSpeed(uint8_t speed) { showpiece_.SetSpeed(speed); }

  /*!
   * \brief Sets the piece the showpiece overlay shows, from its next start on.
   *
   * \param[in] piece The piece.
   * \return Ok, or OverlayError::kInvalidPiece if `piece` is none; the piece is then left as it
   *         was.
   */
  utl::Status SetShowpiecePiece(Showpiece::PieceType piece) { return showpiece_.SetPiece(piece); }

  /*!
   * \brief Switches the showpiece overlay on or off.
   *
   * Switching on an overlay that is on leaves it as it is. Switching off ends a show at once.
   *
   * \param[in] is_active True to switch it on, false to switch it off.
   */
  void SetShowpieceIsActive(bool is_active) { showpiece_.SetIsActive(is_active); }
#endif

  /*!
   * \brief Puts every overlay back to how a new clock has it: switched off, a period of 1 minute,
   *        an endurance of 1 second, no month, day or valid-in-days, speed 1, the font
   *        Text::FontType::kFont10x10, and an empty text; but the showpiece overlay switched on,
   *        with the fireworks, for 1 January at 0:00.
   *
   * Every overlay back to what it starts with, the same way Display, Clock, Animations and
   * Illuminance answer persistence::Reset(). Here since the overlays are stored - before that a
   * reset had nothing of theirs to undo.
   *
   * An overlay that shows ends its show first, as Abort() would end it.
   */
  void ResetToDefaults();

  /*!
   * \brief Starts the overlays in their periods, keeps the one that shows going and ends it when
   *        its endurance has run out.
   *
   * It acts only when the second of RealTimeClock differs from the one it last acted on, so once
   * per second, however often the scheduler calls it. While an overlay shows, it counts the show
   * timer down and starts the overlay's text again whenever Text has gone through it; on the
   * second that runs the timer out, it ends the overlay. While none shows, it starts the first
   * one that is due, in the order date, temperature, text, showpiece. It draws and shows nothing
   * itself.
   */
  void Task();

#if OVERLAYS_SUPPORT_DATE
  /*!
   * \brief Starts the date overlay now instead of at its next period.
   *
   * It starts whatever the minute, the second, its month and its day, and holds the display for
   * its endurance as if its period had started it. Without the "show now" procedures an overlay
   * can only be watched by waiting for its period, which is also what makes one hard to develop
   * against. RpcIdType::kOverlayDateShow calls this.
   *
   * \return Ok, or OverlayError::kSwitchedOff if the date overlay is switched off or
   *         OverlayError::kBusy if an overlay shows already, this one included; nothing is started
   *         then.
   */
  utl::Status ShowDateNow();
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
  /*!
   * \brief Starts the temperature overlay now instead of at its next period.
   *
   * It starts as ShowDateNow() starts the date overlay. RpcIdType::kOverlayTemperatureShow calls
   * this.
   *
   * \return Ok, or OverlayError::kSwitchedOff if the temperature overlay is switched off,
   *         OverlayError::kNothingToShow if Temperature has no reading, or OverlayError::kBusy if
   *         an overlay shows already, this one included; nothing is started then.
   */
  utl::Status ShowTemperatureNow();
#endif
#if OVERLAYS_SUPPORT_TEXT
  /*!
   * \brief Starts the text overlay now instead of at its next period.
   *
   * It starts as ShowDateNow() starts the date overlay, an empty text included, which then holds
   * the display for the endurance with nothing to shift. RpcIdType::kOverlayTextShow calls this.
   *
   * \return Ok, or OverlayError::kSwitchedOff if the text overlay is switched off or
   *         OverlayError::kBusy if an overlay shows already, this one included; nothing is started
   *         then.
   */
  utl::Status ShowTextNow();
#endif
#if OVERLAYS_SUPPORT_SHOWPIECE
  /*!
   * \brief Starts the showpiece overlay now instead of at its hour and minute.
   *
   * It starts as ShowDateNow() starts the date overlay. RpcIdType::kOverlayShowpieceShow calls
   * this.
   *
   * \return Ok, or OverlayError::kSwitchedOff if the showpiece overlay is switched off or
   *         OverlayError::kBusy if an overlay shows already, this one included; nothing is started
   *         then.
   */
  utl::Status ShowShowpieceNow();
#endif

  /*!
   * \brief Ends the overlay that shows.
   *
   * Through the same transition the expired show timer takes: the overlay stops its text where
   * the shift stands and goes back to idle, to start again at its next period. What brings the
   * clock back afterwards is DisplayManager, which redraws once it sees that no overlay is
   * showing any more. RpcIdType::kOverlayAbort calls this.
   *
   * \return Ok, or OverlayError::kNoneShowing if no overlay shows; nothing is changed then.
   */
  utl::Status Abort();
};

#endif  // WORDCLOCK_SRC_OVERLAY_OVERLAYS_H_
