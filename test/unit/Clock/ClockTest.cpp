// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The four wordings, the five-minute raster, and what the clock refuses.

#include "Clock.h"

#include <gtest/gtest.h>

#include <array>

#include "ClockError.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Clock/ClockFixture.h"
#include "test/support/printers.h"
#include "utl/utility.h"

namespace {

/*!
 * Test that the four regional wordings, at the four times where they part company, differ in how
 * the quarters are said and in whether twenty past is counted from the hour or from the half hour,
 * and in nothing else. This is the table in docs/serial-commands.md, asserted rather than
 * described.
 * What makes it worth pinning is that all four share one pair of tables, indexed by mode - a row
 * edited in the wrong one is a clock that is wrong in one region and right in the other three.
 *
 * - Quarter past four and quarter to five: the quarters, said after the hour or towards the next.
 * - Twenty past four and twenty to five: counted from the hour or from the half hour.
 * - The full and the half hour say "it is" either way; the times between only when it is set
 *   permanently, both answers of that setting asked.
 */
TEST_F(ClockTest, SpeaksEachRegionalWording) {
  Clock& clock{Clock::GetInstance()};

  // Quarter past four: named after the hour it is past, or after the one it counts
  // towards.
  clock.SetMode(Clock::ModeType::kWessi);
  EXPECT_TRUE(WordsContain(WordsAt(4u, 15u), display_words::WordIdType::kNach))
      << "Wessi says a quarter *past* four";
  clock.SetMode(Clock::ModeType::kOssi);
  EXPECT_FALSE(WordsContain(WordsAt(4u, 15u), display_words::WordIdType::kNach))
      << "Ossi says viertel five, with no past in it";
  EXPECT_TRUE(WordsContain(WordsAt(4u, 15u), display_words::WordIdType::kViertel))
      << "and it is still a quarter";

  /* Quarter to five: the same difference, from the other side. */
  clock.SetMode(Clock::ModeType::kWessi);
  EXPECT_TRUE(WordsContain(WordsAt(4u, 45u), display_words::WordIdType::kVor))
      << "Wessi says a quarter *to* five";
  clock.SetMode(Clock::ModeType::kSchwaben);
  EXPECT_TRUE(WordsContain(WordsAt(4u, 45u), display_words::WordIdType::kDreiviertel))
      << "Schwaben says three quarters five";
  EXPECT_FALSE(WordsContain(WordsAt(4u, 45u), display_words::WordIdType::kVor))
      << "which has no to in it";

  /* Twenty past four: counted from the hour, or as ten before half five. */
  clock.SetMode(Clock::ModeType::kRheinRuhr);
  EXPECT_TRUE(WordsContain(WordsAt(4u, 20u), display_words::WordIdType::kNach))
      << "Rhein-Ruhr counts twenty past the hour";
  EXPECT_FALSE(WordsContain(WordsAt(4u, 20u), display_words::WordIdType::kHalb))
      << "and does not reach for the half hour";
  clock.SetMode(Clock::ModeType::kWessi);
  EXPECT_TRUE(WordsContain(WordsAt(4u, 20u), display_words::WordIdType::kHalb))
      << "Wessi counts ten before half five";
  EXPECT_TRUE(WordsContain(WordsAt(4u, 20u), display_words::WordIdType::kVor))
      << "which is a before";

  /* Twenty to five, the mirror of it. */
  clock.SetMode(Clock::ModeType::kRheinRuhr);
  EXPECT_TRUE(WordsContain(WordsAt(4u, 40u), display_words::WordIdType::kVor))
      << "Rhein-Ruhr counts twenty to the hour";
  clock.SetMode(Clock::ModeType::kWessi);
  EXPECT_TRUE(WordsContain(WordsAt(4u, 40u), display_words::WordIdType::kHalb))
      << "Wessi counts ten past half five";
  EXPECT_TRUE(WordsContain(WordsAt(4u, 40u), display_words::WordIdType::kNach))
      << "which is a past";

  /*
   * And what none of them differ in: the full hour and the half hour always say "it is".
   * Whether the times between them do is the one thing about the wording that is a
   * setting, so both of its answers are asked here rather than whichever one the build
   * happens to carry.
   */
  clock.SetMode(Clock::ModeType::kWessi);
  bool const show_it_is_permanently_before{clock.GetShowItIsPermanently()};

  clock.SetShowItIsPermanently(false);
  EXPECT_TRUE(WordsAt(4u, 0u).GetShowItIs()) << "the full hour says it is";
  EXPECT_TRUE(WordsAt(4u, 30u).GetShowItIs()) << "and so does the half hour";
  EXPECT_FALSE(WordsAt(4u, 5u).GetShowItIs()) << "five past does not";
  EXPECT_FALSE(WordsAt(4u, 45u).GetShowItIs()) << "and neither does a quarter to";

  clock.SetShowItIsPermanently(true);
  EXPECT_TRUE(WordsAt(4u, 5u).GetShowItIs()) << "with it is set permanently, five past says it too";
  EXPECT_TRUE(WordsAt(4u, 45u).GetShowItIs()) << "and so does a quarter to";
  EXPECT_TRUE(WordsAt(4u, 0u).GetShowItIs()) << "and the full hour still does";

  clock.SetShowItIsPermanently(show_it_is_permanently_before);
}

/*!
 * Test that the words change on every five-minute step and on none of the minutes between, over
 * the whole day rather than at a few sample times: the premise of driving the display off the word
 * set instead of off the minute.
 */
TEST_F(ClockTest, ChangesTheWordsOnFiveMinuteStepsOnly) {
  Clock::GetInstance().SetMode(Clock::ModeType::kWessi);

  ClockWords previous_words{WordsAt(0u, 0u)};

  for (uint8_t hour{0u}; hour < 24u; hour++) {
    for (uint8_t minute{0u}; minute < 60u; minute++) {
      if ((hour == 0u) && (minute == 0u)) {
        continue;
      }

      ClockWords const words{WordsAt(hour, minute)};
      bool const is_step{(minute % 5u) == 0u};

      if (is_step) {
        EXPECT_NE(words, previous_words) << "every five-minute step must change the words";
      } else {
        EXPECT_EQ(words, previous_words) << "minutes inside a step must leave the words alone";
      }
      previous_words = words;
    }
  }
}

/*!
 * Test that a change of the mode changes the words at a quarter past, where Wessi and Ossi part
 * company, and that a mode past the last is refused and the wording kept.
 *
 * - Wessi, then Ossi: other words.
 * - Back to Wessi: the same words as before.
 * - A mode past the last: `kInvalidMode`, and the mode is still Wessi.
 */
TEST_F(ClockTest, ChangesTheWordsWithTheModeAndRefusesAnUnknownOne) {
  Clock& clock{Clock::GetInstance()};
  clock.SetMode(Clock::ModeType::kWessi);
  ClockWords const wessi_words{WordsAt(10u, 15u)};

  clock.SetMode(Clock::ModeType::kOssi);
  EXPECT_NE(WordsAt(10u, 15u), wessi_words)
      << "changing the clock mode must change the words where modes differ";

  clock.SetMode(Clock::ModeType::kWessi);
  EXPECT_EQ(WordsAt(10u, 15u), wessi_words)
      << "the same mode and time must produce the same words again";

  EXPECT_TRUE((clock.SetMode(static_cast<Clock::ModeType>(Clock::kNumberOfModes)) ==
               ClockError::kInvalidMode) &&
              (clock.GetMode() == Clock::ModeType::kWessi))
      << "a mode past the last must be rejected, and the wording kept";
}

/*!
 * Test that a step goes one wording further, which is all a knob can ask for, and that the round
 * closes: a walk of as many steps as there are wordings reaches each and arrives back where it
 * started, or a control with no list in front of it can reach a mode and never leave it.
 *
 * - From Wessi, one step per wording: every wording seen, and Wessi again at the end.
 * - A step from the last, Schwaben: the first, Wessi.
 */
TEST_F(ClockTest, StepsThroughEveryWording) {
  Clock& clock{Clock::GetInstance()};
  clock.SetMode(Clock::ModeType::kWessi);

  std::array<bool, Clock::kNumberOfModes> seen{};
  for (uint8_t step{0u}; step < Clock::kNumberOfModes; step++) {
    seen[utl::to_underlying(clock.GetMode())] = true;
    clock.NextMode();
  }

  bool all_seen{true};
  for (bool const was_seen : seen) {
    if (!was_seen) {
      all_seen = false;
    }
  }
  EXPECT_TRUE(all_seen) << "stepping must reach every wording";
  EXPECT_EQ(clock.GetMode(), Clock::ModeType::kWessi)
      << "and must wrap back to the one it started on";

  /* The step itself, said once outright: the mode after the last is the first again. */
  clock.SetMode(Clock::ModeType::kSchwaben);
  clock.NextMode();
  EXPECT_EQ(clock.GetMode(), Clock::ModeType::kWessi)
      << "the wording after the last must be the first";
}

/*!
 * Test that one past the hours and one past the minutes of a day, which no wording has words for,
 * are each refused as an invalid time.
 */
TEST_F(ClockTest, RefusesATimePastTheDay) {
  Clock const& clock{Clock::GetInstance()};
  ClockWords invalid_words;

  EXPECT_EQ(clock.GetClockWords(24u, 0u, invalid_words), ClockError::kInvalidTime)
      << "hour 24 must be rejected";
  EXPECT_EQ(clock.GetClockWords(10u, 60u, invalid_words), ClockError::kInvalidTime)
      << "minute 60 must be rejected";
}

}  // namespace
