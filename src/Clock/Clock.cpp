// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The word tables of the clock dialects and how a time is looked up in them.
 */

#include "Clock.h"

#include "ClockError.h"
#include "Display.h"
#include "Display/display_words.h"
#include "WordclockPlatform.h"

/*
 * The hour words: one row per HourModeType, and in it one element per hour of the face, from
 * 0 for twelve to 11. The full hour is said with UHR, as EIN UHR; any other time without it,
 * as ZEHN NACH EINS.
 */
Clock::HoursTableType const Clock::kHoursTable PROGMEM{
    {{{
         // HourModeType::kFullHour: hh:00
         {display_words::WordIdType::kHourZwoelf, display_words::WordIdType::kUhr},  // 00:00
         {display_words::WordIdType::kHourEin, display_words::WordIdType::kUhr},     // 01:00
         {display_words::WordIdType::kHourZwei, display_words::WordIdType::kUhr},    // 02:00
         {display_words::WordIdType::kHourDrei, display_words::WordIdType::kUhr},    // 03:00
         {display_words::WordIdType::kHourVier, display_words::WordIdType::kUhr},    // 04:00
         {display_words::WordIdType::kHourFuenf, display_words::WordIdType::kUhr},   // 05:00
         {display_words::WordIdType::kHourSechs, display_words::WordIdType::kUhr},   // 06:00
         {display_words::WordIdType::kHourSieben, display_words::WordIdType::kUhr},  // 07:00
         {display_words::WordIdType::kHourAcht, display_words::WordIdType::kUhr},    // 08:00
         {display_words::WordIdType::kHourNeun, display_words::WordIdType::kUhr},    // 09:00
         {display_words::WordIdType::kHourZehn, display_words::WordIdType::kUhr},    // 10:00
         {display_words::WordIdType::kHourElf, display_words::WordIdType::kUhr}      // 11:00
     }},
     {{
         // HourModeType::kNoFullHour: hh:mm
         {display_words::WordIdType::kHourZwoelf, display_words::WordIdType::kNone},  // 00:mm
         {display_words::WordIdType::kHourEins, display_words::WordIdType::kNone},    // 01:mm
         {display_words::WordIdType::kHourZwei, display_words::WordIdType::kNone},    // 02:mm
         {display_words::WordIdType::kHourDrei, display_words::WordIdType::kNone},    // 03:mm
         {display_words::WordIdType::kHourVier, display_words::WordIdType::kNone},    // 04:mm
         {display_words::WordIdType::kHourFuenf, display_words::WordIdType::kNone},   // 05:mm
         {display_words::WordIdType::kHourSechs, display_words::WordIdType::kNone},   // 06:mm
         {display_words::WordIdType::kHourSieben, display_words::WordIdType::kNone},  // 07:mm
         {display_words::WordIdType::kHourAcht, display_words::WordIdType::kNone},    // 08:mm
         {display_words::WordIdType::kHourNeun, display_words::WordIdType::kNone},    // 09:mm
         {display_words::WordIdType::kHourZehn, display_words::WordIdType::kNone},    // 10:mm
         {display_words::WordIdType::kHourElf, display_words::WordIdType::kNone}      // 11:mm
     }}}};

/*
 * The minute words: one row per ModeType, and in it one element per step of five minutes,
 * from 0 for the full hour to 11 for 55 minutes past. Each element also says whether the hour
 * is said as a full hour, and what is added to it: 1 where the words count towards the next
 * hour, as ZEHN VOR HALB VIER at 3:20 does.
 */
Clock::MinutesTableType const Clock::kMinutesTable PROGMEM{
    {{{
         // ModeType::kWessi
         {HourModeType::kFullHour,
          0u,
          {display_words::WordIdType::kNone, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 00
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 05
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 10
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kViertel, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 15
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kVor,
           display_words::WordIdType::kHalb}},  // 20
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kVor,
           display_words::WordIdType::kHalb}},  // 25
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kHalb, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 30
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kNach,
           display_words::WordIdType::kHalb}},  // 35
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kNach,
           display_words::WordIdType::kHalb}},  // 40
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kViertel, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 45
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 50
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 55
     }},
     {{
         // ModeType::kOssi
         {HourModeType::kFullHour,
          0u,
          {display_words::WordIdType::kNone, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 00
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 05
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 10
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kViertel, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 15
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kVor,
           display_words::WordIdType::kHalb}},  // 20
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kVor,
           display_words::WordIdType::kHalb}},  // 25
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kHalb, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 30
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kNach,
           display_words::WordIdType::kHalb}},  // 35
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kNach,
           display_words::WordIdType::kHalb}},  // 40
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kDreiviertel, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 45
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 50
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 55
     }},
     {{
         // ModeType::kRheinRuhr
         {HourModeType::kFullHour,
          0u,
          {display_words::WordIdType::kNone, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 00
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 05
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 10
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kViertel, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 15
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kZwanzig, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 20
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kVor,
           display_words::WordIdType::kHalb}},  // 25
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kHalb, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 30
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kNach,
           display_words::WordIdType::kHalb}},  // 35
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZwanzig, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 40
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kViertel, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 45
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 50
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 55
     }},
     {{
         // ModeType::kSchwaben
         {HourModeType::kFullHour,
          0u,
          {display_words::WordIdType::kNone, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 00
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 05
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 10
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kViertel, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 15
         {HourModeType::kNoFullHour,
          0u,
          {display_words::WordIdType::kZwanzig, display_words::WordIdType::kNach,
           display_words::WordIdType::kNone}},  // 20
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kVor,
           display_words::WordIdType::kHalb}},  // 25
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kHalb, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 30
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kNach,
           display_words::WordIdType::kHalb}},  // 35
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZwanzig, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 40
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kDreiviertel, display_words::WordIdType::kNone,
           display_words::WordIdType::kNone}},  // 45
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kZehn, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 50
         {HourModeType::kNoFullHour,
          1u,
          {display_words::WordIdType::kFuenf, display_words::WordIdType::kVor,
           display_words::WordIdType::kNone}},  // 55
     }}}};

utl::Status Clock::GetClockWords(uint8_t hour, uint8_t minute, ClockWords& clock_words) const {
  if (!IsTimeValid(hour, minute)) {
    return ClockError::kInvalidTime;
  }
  /*
   * Show "it is" permanently, or only at the full and the half hour. The switch this
   * was is now the default of the setting; what a running clock does is asked here
   * rather than compiled in.
   */
  clock_words.SetShowItIs(show_it_is_permanently_ || CalculateItIs(minute));
  MinuteTableElementType const minutes_table_element{GetMinutesTableElement(minute)};
  hour = Transform24hTo12hFormat(hour);
  // correct the hour offset from the minutes and take care of overflow
  hour = static_cast<uint8_t>((hour + minutes_table_element.hour_offset) % kNumberOfHours);

  clock_words.SetHourWords(GetHoursTableElement(minutes_table_element.hour_mode, hour));
  clock_words.SetMinuteWords(minutes_table_element.words);
  return utl::Status::Ok();
}

utl::Status Clock::GetClockWords(uint8_t hour, uint8_t minute,
                                 ClockWordsListType& clock_words_list) const {
  ClockWords clock_words;
  utl::Status const status{GetClockWords(hour, minute, clock_words)};
  if (status.IsOk()) {
    clock_words_list = clock_words.GetWordsList();
  }
  return status;
}

utl::Status Clock::SetTime(uint8_t hour, uint8_t minute) const {
  ClockWords clock_words;
  utl::Status const status{GetClockWords(hour, minute, clock_words)};
  if (!status.IsOk()) {
    return status;
  }
  // The words of the tables are words of the display, so none of these can be refused.
  if (clock_words.GetShowItIs()) {
    Display::GetInstance().SetWord(display_words::WordIdType::kEs);
    Display::GetInstance().SetWord(display_words::WordIdType::kIst);
  }
  for (uint_fast8_t index{0u};
       (index < clock_words.GetHourWords().size()) &&
       (clock_words.GetHourWord(static_cast<uint8_t>(index)) != display_words::WordIdType::kNone);
       index++) {
    Display::GetInstance().SetWord(clock_words.GetHourWord(static_cast<uint8_t>(index)));
  }
  for (uint_fast8_t index{0u};
       (index < clock_words.GetMinuteWords().size()) &&
       (clock_words.GetMinuteWord(static_cast<uint8_t>(index)) != display_words::WordIdType::kNone);
       index++) {
    Display::GetInstance().SetWord(clock_words.GetMinuteWord(static_cast<uint8_t>(index)));
  }
  return utl::Status::Ok();
}

bool Clock::CalculateItIs(uint8_t minute) {
  uint8_t const minute_steps{static_cast<uint8_t>(minute / kMinuteStepInMinutes)};
  // show "it is" only to full and half hour
  return (minute_steps == 0u) || (minute_steps == (kNumberOfMinuteSteps / 2u));
}

utl::Status Clock::SetMode(ModeType mode) {
  if (!IsModeValid(mode)) {
    return ClockError::kInvalidMode;
  }
  mode_ = mode;
  return utl::Status::Ok();
}

void Clock::SetTime(ClockWords::WordsListType clock_words_table, uint8_t max_length) {
  for (display_words::WordIdType const word_id : clock_words_table) {
    Display::GetInstance().SetWord(word_id, max_length);
  }
}

utl::Status Clock::Show() { return Display::GetInstance().Show(); }

utl::Status Clock::Refresh(uint8_t hour, uint8_t minute) const {
  utl::Status const status{SetTime(hour, minute)};
  utl::Status const shown{Show()};
  return status.IsOk() ? shown : status;
}
