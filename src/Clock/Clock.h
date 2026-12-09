// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The clock: turns a time into the words to show, in the selectable dialects.
 */

#ifndef WORDCLOCK_SRC_CLOCK_CLOCK_H_
#define WORDCLOCK_SRC_CLOCK_CLOCK_H_

#include "ClockWords.h"
#include "WordclockPlatform.h"
#include "utl/array.h"
#include "utl/flash_span.h"
#include "utl/status.h"
#include "utl/utility.h"

// The configuration: what a build chooses, which CLAUDE.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
/*!
 * \brief Whether a new clock shows ES IST at every time, 1, or only at the full and the half hour,
 *        0.
 *
 * It is the default of Clock::SetShowItIsPermanently(), which changes it while the clock runs.
 */
#define CLOCK_SHOW_IT_IS_PERMANENTLY 1
// NOLINTEND(cppcoreguidelines-macro-usage)
#define CLOCK_INITIAL_MODE ModeType::kWessi /*!< The mode of a new clock. */

/*!
 * \brief The clock: turns a time into the words to light, in one of four regional modes.
 *
 * A time is said in steps of five minutes, rounded down, on a face of twelve hours, in the mode
 * set with SetMode(). ES IST stands at every time, or only at the full and the half hour.
 *
 * SetTime() lights the words in the display's pixels and leaves lit what was lit before; Show()
 * asks the display to show them.
 */
class Clock {
 public:
  /*!
   * \brief The regional modes: the ways of saying the time in German.
   *
   * They differ in how the quarters are said and in whether 20 and 40 minutes past are counted
   * from the hour or from the half hour; each value says 3:15 and 3:20 as an example.
   */
  enum class ModeType : uint8_t {
    kWessi,     /*!< Wessi, the default: VIERTEL NACH DREI at 3:15, ZEHN VOR HALB VIER at 3:20. */
    kOssi,      /*!< Ossi: VIERTEL VIER at 3:15, ZEHN VOR HALB VIER at 3:20. */
    kRheinRuhr, /*!< Rhein-Ruhr: VIERTEL NACH DREI at 3:15, ZWANZIG NACH DREI at 3:20. */
    kSchwaben,  /*!< Schwaben: VIERTEL VIER at 3:15, ZWANZIG NACH DREI at 3:20. */
    kNumberOfModes /*!< The number of modes; not a mode. */
  };

  /*! \brief The number of modes, four. */
  static constexpr uint8_t kNumberOfModes{static_cast<uint8_t>(ModeType::kNumberOfModes)};

  /*! \brief How the hour is said: with UHR at the full hour, without it at any other time. */
  enum class HourModeType : uint8_t {
    kFullHour,         /*!< The full hour, with UHR, as in EIN UHR. */
    kNoFullHour,       /*!< Any other time, without UHR, as in ZEHN NACH EINS. */
    kNumberOfHourModes /*!< The number of hour modes; not an hour mode. */
  };

  /*! \brief One step of five minutes in a mode: how the hour is said, and the minute words. */
  struct MinuteType {
    HourModeType hour_mode; /*!< Whether the hour is said as a full hour, with UHR. */
    /*!
     * \brief What is added to the hour: 1 where the words count towards the next hour, as ZEHN VOR
     *        HALB VIER at 3:20 does, and 0 otherwise.
     */
    uint8_t hour_offset;
    ClockWords::MinutesWordsType words; /*!< The minute words, `kNone` in each unused place. */
  };

  /*! \brief A time of day in hours and minutes, as SetTime(TimeType) takes it. */
  struct TimeType {
    uint8_t hour;   /*!< The hour, 0 to 23. */
    uint8_t minute; /*!< The minute, 0 to 59. */
  };

 private:
  using HourType = ClockWords::HourWordsType;
  using ClockWordsListType = ClockWords::WordsListType;

  using HourTableElementType = HourType;
  using MinuteTableElementType = MinuteType;

  static constexpr uint8_t kNumberOfHours{12u};          /*!< The hours of the clock face. */
  static constexpr uint8_t kNumberOfHoursPerDay{24u};    /*!< The hours of a day. */
  static constexpr uint8_t kNumberOfMinutesPerHour{60u}; /*!< The minutes of an hour. */
  static constexpr uint8_t kMinuteStepInMinutes{5u};  /*!< The minutes of one step of the words. */
  static constexpr uint8_t kNumberOfMinuteSteps{12u}; /*!< The steps of an hour. */

  static constexpr bool kShowItIsPermanentlyInitValue{CLOCK_SHOW_IT_IS_PERMANENTLY != 0};

  ModeType mode_{CLOCK_INITIAL_MODE};
  /*
   * Whether "es ist" stands in every time or only in the two it is said in. A setting
   * rather than the compile-time switch it was: both are ways German tells the time, the
   * clock can say either, and which one somebody wants is not a property of the build.
   */
  bool show_it_is_permanently_{kShowItIsPermanentlyInitValue};

  static constexpr uint8_t kNumberOfHourModes{
      static_cast<uint8_t>(HourModeType::kNumberOfHourModes)};

  // One row per hour mode and per mode; Clock.cpp says what each holds.
  using HoursTableType = utl::array<utl::array<HourType, kNumberOfHours>, kNumberOfHourModes>;
  using MinutesTableType = utl::array<utl::array<MinuteType, kNumberOfMinuteSteps>, kNumberOfModes>;

  // NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
  static HoursTableType const kHoursTable;
  static MinutesTableType const kMinutesTable;
  // NOLINTEND(bugprone-dynamic-static-initializers)

  explicit constexpr Clock(ModeType mode) : mode_{mode} {}
  ~Clock() = default;

  /*
   * memcpy_P() rather than utl::flash_span, which hands an element out by value through a union of
   * its bytes and so copies it once more. A step is five bytes on the AVR, which no single read
   * covers, and costs 54 bytes of flash that way; an hour, two bytes and one pgm_read_word(), saved
   * 12.
   */
  [[nodiscard]] MinuteTableElementType GetMinutesTableElement(uint8_t minute) const {
    MinuteTableElementType minutes_table_element;
    // NOLINTNEXTLINE(bugprone-unsafe-functions): flash_span costs more, as above.
    memcpy_P(&minutes_table_element,
             &kMinutesTable[utl::to_underlying(mode_)][minute / kMinuteStepInMinutes],
             sizeof(MinuteTableElementType));
    return minutes_table_element;
  }

  static HourTableElementType GetHoursTableElement(HourModeType hour_mode, uint8_t hour) {
    return utl::flash_span<HourTableElementType>{kHoursTable[utl::to_underlying(hour_mode)]}[hour];
  }

  static bool CalculateItIs(uint8_t minute);

  static uint8_t Transform24hTo12hFormat(uint8_t hour) { return hour % kNumberOfHours; }

  static constexpr ModeType ToNextMode(ModeType mode) {
    return ((utl::to_underlying(mode) + 1u) >= kNumberOfModes)
               ? ModeType::kWessi
               : static_cast<ModeType>(utl::to_underlying(mode) + 1u);
  }

 public:
  /*! \brief Returns the one clock. */
  static Clock& GetInstance() {
    static Clock singleton_instance{CLOCK_INITIAL_MODE};
    return singleton_instance;
  }

  /*! \brief Not copied: GetInstance() hands out the one there is. */
  Clock(Clock const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Clock& operator=(Clock const&) = delete;

  /*! \brief Returns the mode. */
  [[nodiscard]] ModeType GetMode() const { return mode_; }

  /*!
   * \brief Returns whether ES IST stands at every time, rather than only at the full and the half
   *        hour.
   */
  [[nodiscard]] bool GetShowItIsPermanently() const { return show_it_is_permanently_; }

  /*!
   * \brief Returns in `clock_words` the words that say `hour`:`minute` in the current mode.
   *
   * The minute is rounded down to its step of five. The hour is taken modulo 12, and where the
   * words count towards the next hour, as ZEHN VOR HALB VIER at 3:20 does, they name that hour.
   * ES IST stands as GetShowItIsPermanently() says. Nothing is lit.
   *
   * \param[in] hour The hour, 0 to 23.
   * \param[in] minute The minute, 0 to 59.
   * \param[out] clock_words The words of the time.
   * \return Ok, or ClockError::kInvalidTime if `hour` is above 23 or `minute` above 59;
   *         `clock_words` is then left as it was.
   */
  utl::Status GetClockWords(uint8_t hour, uint8_t minute, ClockWords& clock_words) const;

  /*!
   * \brief Returns in `clock_words_list` the words that say `hour`:`minute` in the current mode, as
   *        one flat list.
   *
   * The list is what ClockWords::GetWordsList() makes of the words the other overload returns.
   *
   * \param[in] hour The hour, 0 to 23.
   * \param[in] minute The minute, 0 to 59.
   * \param[out] clock_words_list The words of the time.
   * \return Ok, or ClockError::kInvalidTime if `hour` is above 23 or `minute` above 59;
   *         `clock_words_list` is then left as it was.
   */
  utl::Status GetClockWords(uint8_t hour, uint8_t minute,
                            ClockWordsListType& clock_words_list) const;

  /*!
   * \brief Sets whether ES IST stands at every time, or only at the full and the half hour.
   *
   * \param[in] show_it_is_permanently True for every time, false for the full and the half hour
   *                                   only.
   */
  void SetShowItIsPermanently(bool show_it_is_permanently) {
    show_it_is_permanently_ = show_it_is_permanently;
  }

  /*!
   * \brief Sets the mode.
   *
   * \param[in] mode The mode.
   * \return Ok, or ClockError::kInvalidMode if `mode` is not a mode, such as `kNumberOfModes`; the
   *         mode is then left as it was.
   */
  utl::Status SetMode(ModeType mode);

  /*!
   * \brief Switches to the next mode, from the last one back to the first.
   *
   * One wording further, wrapping at the last, for a control that cannot name a mode. It draws
   * nothing: the words of the new wording differ from the ones DisplayManager has latched, so its
   * next task finds the change and puts them up the way it does for every other one - with the
   * animation the mode provides, as after `8 -M<id>`. Where two wordings say the same thing at
   * the current time there is nothing to redraw, and nothing happens, which is the right answer
   * rather than a missed one.
   */
  void NextMode() { SetMode(ToNextMode(mode_)); }

  /*!
   * \brief Puts the clock back to how a new clock has it: the mode CLOCK_INITIAL_MODE, and ES IST
   *        as CLOCK_SHOW_IT_IS_PERMANENTLY says.
   */
  void ResetToDefaults() {
    SetMode(CLOCK_INITIAL_MODE);
    show_it_is_permanently_ = kShowItIsPermanentlyInitValue;
  }

  /*!
   * \brief Returns whether `mode` is one of the modes.
   *
   * \param[in] mode The mode to check.
   * \return True if `mode` lies below `kNumberOfModes`.
   */
  static bool IsModeValid(ModeType mode) { return mode < ModeType::kNumberOfModes; }

  /*!
   * \brief Returns whether `hour` and `minute` are a time of the day.
   *
   * \param[in] hour The hour.
   * \param[in] minute The minute.
   * \return True if `hour` lies below 24 and `minute` below 60.
   */
  static constexpr bool IsTimeValid(uint8_t hour, uint8_t minute) {
    return (hour < kNumberOfHoursPerDay) && (minute < kNumberOfMinutesPerHour);
  }

  /*!
   * \brief Lights the words that say `time` in the current mode.
   *
   * \param[in] time The time, its hour 0 to 23 and its minute 0 to 59.
   * \return Ok, or ClockError::kInvalidTime if the hour is above 23 or the minute above 59; nothing
   *         is then lit.
   */
  [[nodiscard]] utl::Status SetTime(TimeType time) const { return SetTime(time.hour, time.minute); }

  /*!
   * \brief Lights the words that say `hour`:`minute` in the current mode.
   *
   * ES IST where it stands, the hour words and the minute words go into the display's pixels
   * through Display::SetWord(), each word whole. What was lit before stays lit.
   *
   * \param[in] hour The hour, 0 to 23.
   * \param[in] minute The minute, 0 to 59.
   * \return Ok, or ClockError::kInvalidTime if `hour` is above 23 or `minute` above 59; nothing is
   *         then lit.
   */
  [[nodiscard]] utl::Status SetTime(uint8_t hour, uint8_t minute) const;

  /*!
   * \brief Lights the words of `clock_words_table`, each word whole.
   *
   * \param[in] clock_words_table The words, as GetClockWords() returns them; a place that holds
   *                              `kNone` lights nothing.
   */
  static void SetTime(ClockWords::WordsListType clock_words_table) {
    SetTime(clock_words_table, 0u);
  }

  /*!
   * \brief Lights the first `max_length` letters of each word of `clock_words_table`.
   *
   * What was lit before stays lit.
   *
   * \param[in] clock_words_table The words, as GetClockWords() returns them; a place that holds
   *                              `kNone` lights nothing.
   * \param[in] max_length The letters to light of each word; 0, or a length the word does not
   *                       exceed, lights it whole.
   */
  static void SetTime(ClockWords::WordsListType clock_words_table, uint8_t max_length);

  /*!
   * \brief Asks the display to show what is lit, through Display::Show().
   *
   * \return What Display::Show() returns, Ok on every backend.
   */
  static utl::Status Show();

  /*!
   * \brief Lights the words that say `hour`:`minute` in the current mode, and has the display show
   *        them.
   *
   * \param[in] hour The hour, 0 to 23.
   * \param[in] minute The minute, 0 to 59.
   * \return Ok, or the error of SetTime(uint8_t, uint8_t), else that of Show(); Show() is called
   *         either way.
   */
  [[nodiscard]] utl::Status Refresh(uint8_t hour, uint8_t minute) const;
};

#endif  // WORDCLOCK_SRC_CLOCK_CLOCK_H_
