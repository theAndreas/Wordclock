// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The words of the clock, by id, and where each sits on the letter grid.
 */

#ifndef WORDCLOCK_SRC_DISPLAY_DISPLAY_WORDS_H_
#define WORDCLOCK_SRC_DISPLAY_DISPLAY_WORDS_H_

#include <stdint.h>

#include "DisplayWord.h"
#include "utl/result.h"

/*!
 * \brief The words of the clock: where each word stands on the letter grid, by id.
 *
 * A word is the column and the row of its first letter, counted from 0 as in display_characters,
 * and its length; it runs along its row towards the higher columns.
 *
 * Every reader comes in two forms, and the argument list says which: the one taking a reference
 * answers whether the word exists, the one taking none answers the word. Both check. A word that
 * is not in the table has no place on the plate, which is what a length of zero says, and a word
 * of zero length lights nothing.
 */
namespace display_words {

/*! \brief The words of the clock, by id. */
enum class WordIdType : uint8_t {
  kNone,         /*!< No word: its length of 0 lights nothing. */
  kEs,           /*!< The word ES. */
  kIst,          /*!< The word IST. */
  kFuenf,        /*!< The word FUENF of the minutes. */
  kZehn,         /*!< The word ZEHN of the minutes. */
  kZwanzig,      /*!< The word ZWANZIG. */
  kDrei,         /*!< The word DREI of the minutes, the DREI of DREIVIERTEL. */
  kVier,         /*!< The word VIER of the minutes, the VIER of VIERTEL. */
  kViertel,      /*!< The word VIERTEL. */
  kDreiviertel,  /*!< The word DREIVIERTEL. */
  kNach,         /*!< The word NACH. */
  kVor,          /*!< The word VOR. */
  kHalb,         /*!< The word HALB. */
  kHourZwoelf,   /*!< The hour ZWOELF. */
  kHourZwei,     /*!< The hour ZWEI. */
  kHourEin,      /*!< The hour EIN, as in EIN UHR. */
  kHourEins,     /*!< The hour EINS, as in ZEHN NACH EINS. */
  kHourSieben,   /*!< The hour SIEBEN. */
  kHourDrei,     /*!< The hour DREI. */
  kHourFuenf,    /*!< The hour FUENF. */
  kHourElf,      /*!< The hour ELF. */
  kHourNeun,     /*!< The hour NEUN. */
  kHourVier,     /*!< The hour VIER. */
  kHourAcht,     /*!< The hour ACHT. */
  kHourZehn,     /*!< The hour ZEHN. */
  kHourSechs,    /*!< The hour SECHS. */
  kUhr,          /*!< The word UHR of the full hour. */
  kNumberOfWords /*!< The number of words; not a word. */
};

/*! \brief The number of words, `kNone` included. */
constexpr uint8_t kNumberOfWords{static_cast<uint8_t>(WordIdType::kNumberOfWords)};

/*! \brief An entry of the word table: a DisplayWord. */
using DisplayWordsTableElementType = DisplayWord;

/*!
 * \brief Returns where the word `word_id` stands, or why not.
 *
 * \param[in] word_id The id of the word.
 * \return The column and the row of its first letter, and its length, or
 *         utl::IndexError::kOutOfRange if `word_id` is not a word, such as `kNumberOfWords`.
 */
utl::Result<DisplayWord> GetDisplayWordAt(WordIdType word_id);

/*!
 * \brief Returns the length of the word `word_id`, or why not.
 *
 * \param[in] word_id The id of the word.
 * \return The number of its letters, or utl::IndexError::kOutOfRange if `word_id` is not a word,
 *         such as `kNumberOfWords`.
 */
utl::Result<uint8_t> GetDisplayWordLengthAt(WordIdType word_id);

/*!
 * \brief Returns the column of the first letter of the word `word_id`, or why not.
 *
 * \param[in] word_id The id of the word.
 * \return The column, counted from 0, or utl::IndexError::kOutOfRange if `word_id` is not a word,
 *         such as `kNumberOfWords`.
 */
utl::Result<uint8_t> GetDisplayWordColumnAt(WordIdType word_id);

/*!
 * \brief Returns the row of the word `word_id`, or why not.
 *
 * \param[in] word_id The id of the word.
 * \return The row, counted from 0, or utl::IndexError::kOutOfRange if `word_id` is not a word, such
 *         as `kNumberOfWords`.
 */
utl::Result<uint8_t> GetDisplayWordRowAt(WordIdType word_id);

/*!
 * \brief Returns where the word `word_id` stands.
 *
 * \param[in] word_id The id of the word.
 * \return The column and the row of its first letter, and its length; a word of length 0 at column
 *         0 of row 0 if `word_id` is not a word.
 */
DisplayWord GetDisplayWord(WordIdType word_id);

/*!
 * \brief Returns the row of the word `word_id`.
 *
 * \param[in] word_id The id of the word.
 * \return The row, counted from 0, or 0 if `word_id` is not a word.
 */
uint8_t GetDisplayWordRow(WordIdType word_id);

/*!
 * \brief Returns the column of the first letter of the word `word_id`.
 *
 * \param[in] word_id The id of the word.
 * \return The column, counted from 0, or 0 if `word_id` is not a word.
 */
uint8_t GetDisplayWordColumn(WordIdType word_id);

/*!
 * \brief Returns the length of the word `word_id`.
 *
 * \param[in] word_id The id of the word.
 * \return The number of its letters, or 0 if `word_id` is not a word.
 */
uint8_t GetDisplayWordLength(WordIdType word_id);

/*!
 * \brief Returns whether `word_id` is a word of the table, `kNone` included.
 *
 * \param[in] word_id The id.
 * \return True if it lies below `kNumberOfWords`.
 */
constexpr bool IsWordIdValid(WordIdType word_id) { return word_id < WordIdType::kNumberOfWords; }
}  // namespace display_words

#endif  // WORDCLOCK_SRC_DISPLAY_DISPLAY_WORDS_H_
