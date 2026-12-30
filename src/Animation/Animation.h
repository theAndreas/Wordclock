// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The base class of all animations, with the state and helpers they share.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_ANIMATION_H_
#define WORDCLOCK_SRC_ANIMATION_ANIMATION_H_

#include <stdint.h>

#include "ClockWords.h"
#include "utl/bit.h"
#include "utl/status.h"

/*!
 * \brief The base of every animation: its state, and the helpers the animations share.
 *
 * An animation carries the display from the time it shows to a new one, in up to two phases:
 * StateType::kClearTime takes the previous time off, StateType::kSetTime puts the new one on.
 * Each animation derives from this class and has an `Init()`, a `SetTime(uint8_t, uint8_t)` and a
 * `Task()` of its own. They are not virtual: Animations holds every animation and calls them on
 * the one it runs.
 */
class Animation {
 public:
  /*! \brief The state of an animation. */
  enum class StateType : uint8_t {
    kNone,      /*!< Not initialised yet: the state before the first `Init()`. */
    kUninit,    /*!< Not used by any animation. */
    kIdle,      /*!< Initialised and not running: ready to take a new time. */
    kClearTime, /*!< Running, in the phase that takes the previous time off the display. */
    kSetTime    /*!< Running, in the phase that puts the new time on the display. */
  };

  /*!
   * \brief Folds the high half of `hash` onto its low half.
   *
   * The step between the two multiplications by an odd factor of the animations' hashes: the
   * multiplications carry the low bits up, and the fold brings what they scattered back down.
   *
   * \param[in] hash The hash to fold.
   * \return `hash` with its high half XORed onto its low half.
   */
  static constexpr uint8_t FoldHash(uint8_t hash) {
    return utl::Bit<uint8_t>::ToggleBitGroup(hash,
                                             utl::Bit<uint8_t>::ShiftDown(hash, kHashHalfBits));
  }

  /*!
   * \brief Scales `hash`, from 0 to 255, to a value from 0 to `number_of_values` - 1.
   *
   * By a multiplication rather than a modulo, which would favour the lower values, as 256 is not a
   * multiple of every number.
   *
   * \param[in] hash The hash to scale.
   * \param[in] number_of_values How many values the result is taken from.
   * \return A value from 0 to `number_of_values` - 1.
   */
  static constexpr uint8_t ScaleHash(uint8_t hash, uint8_t number_of_values) {
    return static_cast<uint8_t>(
        utl::Bit<unsigned>::ShiftDown(static_cast<unsigned>(hash) * number_of_values, kHashBits));
  }

 protected:
  /*! \brief The bits of a hash, a byte. */
  static constexpr uint8_t kHashBits{8u};
  /*! \brief Half of them, what FoldHash() shifts by. */
  static constexpr uint8_t kHashHalfBits{kHashBits / 2u};
  /*! \brief The odd factor of the hash in SelectByTime(). */
  static constexpr uint8_t kSelectHashFactor{181u};
  /*!
   * \brief The minutes of an hour, to count a time of day in minutes.
   *
   * Unsigned rather than a uint8_t, so the products it starts stay unsigned: promoted to a 16-bit
   * int, the hash in SelectByTime() would overflow it.
   */
  static constexpr unsigned kMinutesPerHour{60u};

  /*! \brief The state the animation is in; each animation moves it on itself. */
  // Protected: each animation reads and sets it throughout its steps, and an accessor pair for
  // that would be the member under another name.
  // NOLINTNEXTLINE(misc-non-private-member-variables-in-classes)
  StateType state_{StateType::kNone};

  /*!
   * \brief Sets the state to `state`.
   *
   * Every animation's own `Init()` calls it with StateType::kIdle.
   *
   * \param[in] state The state.
   */
  void Init(StateType state) { state_ = state; }

  /*!
   * \brief Takes the words of a new time, as the `SetTime()` of an animation begins.
   *
   * The words are taken even while the animation runs, so that it ends on the newest time.
   *
   * \param[in] hour The hour, 0 to 23.
   * \param[in] minute The minute, 0 to 59.
   * \param[out] clock_words_table The words of `hour`:`minute`; left as they were if the time is
   *                               invalid.
   * \return Ok if the animation may start, ClockError::kInvalidTime if `hour` is above 23 or
   *         `minute` above 59, or AnimationError::kBusy if it is not idle.
   */
  utl::Status TakeTime(uint8_t hour, uint8_t minute,
                       ClockWords::WordsListType& clock_words_table) const;

  /*!
   * \brief Draws the words of `clock_words_table` on a cleared display and ends the animation.
   *
   * Every animation whose set phase places the letters itself ends through one of these two
   * instead of just going idle: drawing the target once more makes the last frame authoritative,
   * so a pixel the animation skipped or hit twice cannot leave a word of the previous time
   * behind. AnimationFade ends through FinishWithTime() as well, although its set phase only
   * ramps the brightness of letters already in place: a newer time that arrived while it was
   * fading up is then on the display when it goes idle.
   *
   * Every pixel is turned off, the words are lit through Clock::SetTime(), and the state goes
   * to StateType::kIdle. Nothing is shown; Show() does that.
   *
   * \param[in] clock_words_table The words of the new time, as Clock::GetClockWords() returns them.
   */
  void FinishWithClockWords(ClockWords::WordsListType const& clock_words_table);

  /*!
   * \brief Draws the words of `hour`:`minute` on a cleared display and ends the animation.
   *
   * For the animations that kept the time rather than the word list. It does what
   * FinishWithClockWords() does, with the words Clock::SetTime(uint8_t, uint8_t) lights in the
   * clock's current mode.
   *
   * \param[in] hour The hour, 0 to 23.
   * \param[in] minute The minute, 0 to 59.
   * \note If `hour` or `minute` is out of range, nothing is lit and the display is left cleared.
   */
  void FinishWithTime(uint8_t hour, uint8_t minute);

  /*!
   * \brief Returns a value below `number_of_values` that depends on `hour` and `minute` only.
   *
   * The same time always gives the same value, and from one minute to the next the values
   * scatter as a random generator's would. An animation uses it to vary from one word change to
   * the next, such as in its direction.
   *
   * \param[in] hour The hour.
   * \param[in] minute The minute.
   * \param[in] number_of_values The number of values to choose from.
   * \return The value, from 0 to `number_of_values` - 1; 0 if `number_of_values` is 0.
   */
  static uint8_t SelectByTime(uint8_t hour, uint8_t minute, uint8_t number_of_values);

  /*!
   * \brief Returns a hash of `hour` and `minute`, from 0 to 255, the one SelectByTime() scales.
   *
   * For an animation that needs the whole byte rather than a value below a number, such as a
   * seed to vary an order of its own.
   *
   * \param[in] hour The hour.
   * \param[in] minute The minute.
   * \return The hash.
   */
  static uint8_t HashTime(uint8_t hour, uint8_t minute);

  /*!
   * \brief Makes the pixel at `index` show the new time: lit if a word of `clock_words_table`
   *        covers it, dark otherwise.
   *
   * For the animations that turn the display to the new time pixel by pixel. It writes the
   * pixels of Display and leaves showing them to Show().
   *
   * \param[in] clock_words_table The words of the new time, as Clock::GetClockWords() returns them.
   * \param[in] index The index of the pixel, row * DISPLAY_NUMBER_OF_COLUMNS + column.
   * \return True if the pixel had to change; false if it showed the new time already, or if `index`
   *         lies off the grid, and nothing is written then.
   */
  static bool TurnPixelToClockWords(ClockWords::WordsListType const& clock_words_table,
                                    uint8_t index);

  /*! \brief How far a pixel lies from the centre of the display, in half pixels. */
  struct CentreOffsetType {
    int8_t columns; /*!< To the right of the centre, negative to the left of it. */
    int8_t rows;    /*!< Below the centre, negative above it. */
  };

  /*!
   * \brief Returns how far the pixel at `column` and `row` lies from the centre of the display.
   *
   * In half pixels, so that the centre of a grid with an even number of columns or rows, which
   * lies between two of them, is a whole number too.
   *
   * \param[in] column The column of the grid, counted from 0.
   * \param[in] row The row of the grid, counted from 0.
   * \return The offset; two neighbouring pixels are 2 apart.
   */
  static CentreOffsetType ToCentreOffset(uint8_t column, uint8_t row);

 public:
  /*! \brief Makes an animation in the state StateType::kNone, before its `Init()`. */
  constexpr Animation() = default;

  /*! \brief Returns the state the animation is in. */
  [[nodiscard]] StateType GetState() const { return state_; }

  /*! \copydoc Display::Show() */
  static utl::Status Show();

  /*!
   * \brief Returns whether the pixel at `column` and `row` belongs to a word of
   *        `clock_words_table`.
   *
   * The list is read up to its first `kNone`; a word behind it is not looked at.
   *
   * \param[in] clock_words_table The words, as Clock::GetClockWords() returns them.
   * \param[in] column The column, counted from 0.
   * \param[in] row The row, counted from 0.
   * \return True if a word of the list stands in `row` and covers `column`.
   */
  static bool IsPixelPartOfClockWords(ClockWords::WordsListType clock_words_table, uint8_t column,
                                      uint8_t row);

  /*!
   * \brief Returns whether the pixel at `index` belongs to a word of `clock_words_table`.
   *
   * The list is read up to its first `kNone`; a word behind it is not looked at.
   *
   * \param[in] clock_words_table The words, as Clock::GetClockWords() returns them.
   * \param[in] index The index of the pixel, row * DISPLAY_NUMBER_OF_COLUMNS + column.
   * \return True if a word of the list covers the pixel.
   */
  static bool IsPixelPartOfClockWords(ClockWords::WordsListType clock_words_table, uint8_t index);
};

#endif  // WORDCLOCK_SRC_ANIMATION_ANIMATION_H_
