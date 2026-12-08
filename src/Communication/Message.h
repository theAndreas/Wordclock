// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief A line from the serial port: a fixed buffer to add characters to and search.
 */

#ifndef WORDCLOCK_SRC_COMMUNICATION_MESSAGE_H_
#define WORDCLOCK_SRC_COMMUNICATION_MESSAGE_H_

#include <stddef.h>

#include "Arduino.h"
#include "CommunicationError.h"
#include "utl/array.h"
#include "utl/null_character.h"
#include "utl/status.h"
#include "utl/string_view.h"

// The configuration: what a build chooses, which CLAUDE.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
#define MESSAGE_LENGTH 50u /*!< The size of a line's buffer, its terminator included. */
// NOLINTEND(cppcoreguidelines-macro-usage)

/*!
 * \brief A line from the serial port: a buffer of MESSAGE_LENGTH characters that holds a terminated
 *        string of up to MESSAGE_LENGTH - 1 of them.
 *
 * AddChar() appends one character at a time and refuses one once the buffer is full. Find() and
 * Contains() search the line, and GetMessage() hands it out as a string.
 */
class Message {
 public:
  static constexpr size_t kMessageLength{MESSAGE_LENGTH}; /*!< The size of the buffer. */
  static constexpr size_t npos{
      static_cast<size_t>(-1)}; /*!< What Find() returns for no finding, SIZE_MAX. */
  static constexpr char kNullCharacter{utl::kNullCharacter}; /*!< The terminator. */

 private:
  utl::array<char, kMessageLength> buffer_{};
  // The line without its terminator.
  [[nodiscard]] utl::string_view View() const { return utl::string_view{buffer_.data()}; }

 public:
  /*! \brief Makes an empty line. */
  Message() { Clear(); }

  /*!
   * \brief Returns the line from `position` on, a terminated string.
   *
   * \param[in] position Where the string starts, 0 for the whole line.
   * \pre `position` is at most Length(); it is not checked.
   */
  [[nodiscard]] char const* GetMessage(size_t position = 0u) const { return &buffer_[position]; }
  /*!
   * \brief Returns the character at `position`, the terminator at Length().
   *
   * \param[in] position The position.
   * \pre `position` is at most Length(); it is not checked.
   */
  [[nodiscard]] char GetCharacter(size_t position) const { return buffer_[position]; }

  /*! \brief Empties the line. */
  void Clear() { buffer_[0u] = kNullCharacter; }
  /*! \brief Returns whether the line is empty. */
  [[nodiscard]] bool IsEmpty() const { return buffer_[0u] == kNullCharacter; }

  /*! \brief Returns the number of characters of the line, without its terminator. */
  [[nodiscard]] size_t Length() const { return View().size(); }

  /*!
   * \brief Returns where `string` first occurs in the line, searched from `position` on.
   *
   * \param[in] string The string to find, terminated.
   * \param[in] position Where the search starts, counted from 0.
   * \return The position of the finding's first character, counted from the start of the line, or
   *         npos if there is none.
   * \pre `position` is at most Length(); it is not checked.
   */
  [[nodiscard]] size_t Find(char const* string, size_t position = 0u) const {
    return View().find(utl::string_view{string}, position);
  }

  /*!
   * \brief Returns whether `character` occurs in the line.
   *
   * \param[in] character The character to find.
   * \return True if it does. Always true for kNullCharacter, as the terminator is found.
   */
  [[nodiscard]] bool Contains(char character) const {
    return (character == kNullCharacter) || (View().find(character) != npos);
  }

  /*!
   * \brief Returns where `character` first occurs in the line, searched from `position` on.
   *
   * \param[in] character The character to find.
   * \param[in] position Where the search starts, counted from 0.
   * \return The position of the finding, counted from the start of the line, or npos if there is
   *         none.
   * \pre `position` is at most Length(); it is not checked.
   */
  [[nodiscard]] size_t Find(char character, size_t position = 0u) const {
    // The terminator is found where it stands, as strchr() found it.
    return (character == kNullCharacter) ? Length() : View().find(character, position);
  }

  /*!
   * \brief Appends `character` to the line.
   *
   * Any character is taken. A kNullCharacter ends the line where it is, so it adds nothing.
   *
   * \param[in] character The character.
   * \return Ok, or CommunicationError::kBufferFull if the line already holds MESSAGE_LENGTH - 1
   *         characters; the line is then left as it was.
   */
  utl::Status AddChar(char character) {
    size_t const length{Length()};
    if (length >= (MESSAGE_LENGTH - 1u)) {
      return CommunicationError::kBufferFull;
    }
    buffer_[length] = character;
    buffer_[length + 1u] = kNullCharacter;
    return utl::Status::Ok();
  }
};

#endif  // WORDCLOCK_SRC_COMMUNICATION_MESSAGE_H_
