// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The letters that go and come from the time on the display to a new one.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_LETTERCHANGE_H_
#define WORDCLOCK_SRC_ANIMATION_LETTERCHANGE_H_

#include <stdint.h>

#include "ClockWords.h"
#include "Display.h"
#include "utl/array.h"

/*!
 * \brief The letters that go and come from the time on the display to a new one, for the animations
 *        that fade only those.
 *
 * A letter lit on the display when the animation starts and not part of the new time goes; one
 * part of the new time and not lit at the start comes; every other one stays as it is. An
 * animation takes the display once, when it starts, and then sets the brightness of the letters
 * that go and of those that come on each of its steps.
 */
class LetterChange {
 public:
  /*! \brief The steps of one fade, from the brightness of the display to dark or back. */
  static constexpr uint8_t kSteps{16u};

  /*!
   * \brief The brightness of the letters that go and of those that come, each as
   *        Display::SetPixel() takes it.
   */
  struct LevelsType {
    uint8_t going;  /*!< The brightness of the letters that go. */
    uint8_t coming; /*!< The brightness of the letters that come. */
  };

  /*! \brief Whether there was a letter that goes and one that comes, as SetLevels() found them. */
  struct ChangesType {
    bool is_any_going;  /*!< True if a letter goes. */
    bool is_any_coming; /*!< True if a letter comes. */
  };

  /*! \brief Makes the change with no letter taken: until TakeFromDisplay(), every letter comes. */
  constexpr LetterChange() = default;

  /*! \brief Forgets the letters taken: every letter of a new time then comes. */
  void Reset();

  /*!
   * \brief Takes note of the letters the display shows, which are what the change starts from.
   *
   * Kept rather than read back on each step: a letter that comes is lit as well once it has
   * started, and only this tells it from one that stays.
   */
  void TakeFromDisplay();

  /*!
   * \brief Sets the brightness of every letter that goes and of every letter that comes.
   *
   * It writes the pixels of Display and leaves showing them to Display::Show(). A letter that
   * stays is not written.
   *
   * \param[in] clock_words_table The words of the new time, as Clock::GetClockWords() returns them.
   * \param[in] levels The brightness of the letters that go and of those that come.
   * \return Whether a letter went and whether one came.
   */
  [[nodiscard]] ChangesType SetLevels(ClockWords::WordsListType const& clock_words_table,
                                      LevelsType levels) const;

  /*!
   * \brief Returns the brightness of a letter `steps_lit` steps of kSteps away from dark.
   *
   * \param[in] steps_lit The steps, 0 for dark to kSteps for the brightness of the display.
   * \return The brightness, from 0 to 255, as Display::SetPixel() takes it.
   */
  static constexpr uint8_t ToLevel(uint8_t steps_lit) {
    // In unsigned, as the product does not fit a uint8_t: at most 255 times kSteps.
    return static_cast<uint8_t>((static_cast<unsigned>(kLevelFull) * steps_lit) / kSteps);
  }

  /*!
   * \brief Returns the levels of a crossfade after `steps`: what goes dims as what comes lights up.
   *
   * \param[in] steps The steps taken, 0 to kSteps.
   * \return The brightness of the letters that go and of those that come.
   */
  static constexpr LevelsType ToCrossfade(uint8_t steps) {
    return LevelsType{ToLevel(static_cast<uint8_t>(kSteps - steps)), ToLevel(steps)};
  }

 private:
  /* The brightness of a pixel lit without one of its own, as Display::SetPixel() takes it */
  static constexpr uint8_t kLevelFull{255u};

  /* The letters the display showed when the change was taken, bit n of a row for column n */
  utl::array<Display::PixelRowType, DISPLAY_NUMBER_OF_ROWS> previous_rows_{};

  [[nodiscard]] bool WasPixelLit(uint8_t column, uint8_t row) const;
};

#endif  // WORDCLOCK_SRC_ANIMATION_LETTERCHANGE_H_
