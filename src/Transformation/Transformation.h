// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Shifts of the whole display or of one row or column, optionally rotating.
 */

#ifndef WORDCLOCK_SRC_TRANSFORMATION_TRANSFORMATION_H_
#define WORDCLOCK_SRC_TRANSFORMATION_TRANSFORMATION_H_

#include "Arduino.h"
#include "StandardTypes.h"
#include "utl/status.h"

/*!
 * \brief Shifts of the pixels of the display: of the whole display, or of one row or column.
 *
 * Each shift moves the pixels by one step and writes them through Display. A pixel moves as lit
 * or dark: a lit one is written in the colour the display writes now, not in the colour it had.
 */
class Transformation {
 public:
  /*! \brief Makes the transformation, which holds no state. */
  constexpr Transformation() {}

  /*! \brief Destroys the transformation. */
  ~Transformation() = default;

  /*!
   * \brief Shifts the whole display one column to the left.
   *
   * \param[in] rotate True to bring the leftmost column in again at the right; false turns the new
   *                   column at the right off.
   */
  static void ShiftLeft(bool rotate = false);

  /*!
   * \brief Shifts the whole display one column to the right.
   *
   * \param[in] rotate True to bring the rightmost column in again at the left; false turns the new
   *                   column at the left off.
   */
  static void ShiftRight(bool rotate = false);

  /*!
   * \brief Shifts the whole display one row up.
   *
   * \param[in] rotate True to bring the top row in again at the bottom; false turns the new row at
   *                   the bottom off.
   */
  static void ShiftUp(bool rotate = false);

  /*!
   * \brief Shifts the whole display one row down.
   *
   * \param[in] rotate True to bring the bottom row in again at the top; false turns the new row at
   *                   the top off.
   */
  static void ShiftDown(bool rotate = false);

  /*!
   * \brief Shifts one row one column to the left.
   *
   * \param[in] row The row, counted from 0.
   * \param[in] rotate True to bring the leftmost pixel in again at the right; false turns the new
   *                   pixel at the right off.
   * \return Ok, or utl::IndexError::kOutOfRange if `row` lies off the display; the pixels are then
   *         left as they were.
   */
  static utl::Status ShiftRowLeft(byte row, bool rotate = false);

  /*!
   * \brief Shifts one row one column to the right.
   *
   * \param[in] row The row, counted from 0.
   * \param[in] rotate True to bring the rightmost pixel in again at the left; false turns the new
   *                   pixel at the left off.
   * \return Ok, or utl::IndexError::kOutOfRange if `row` lies off the display; the pixels are then
   *         left as they were.
   */
  static utl::Status ShiftRowRight(byte row, bool rotate = false);

  /*!
   * \brief Shifts one column one row up.
   *
   * \param[in] column The column, counted from 0.
   * \param[in] rotate True to bring the top pixel in again at the bottom; false turns the new pixel
   *                   at the bottom off.
   * \return Ok, or utl::IndexError::kOutOfRange if `column` lies off the display; the pixels are
   *         then left as they were.
   */
  static utl::Status ShiftColumnUp(byte column, bool rotate = false);

  /*!
   * \brief Shifts one column one row down.
   *
   * \param[in] column The column, counted from 0.
   * \param[in] rotate True to bring the bottom pixel in again at the top; false turns the new pixel
   *                   at the top off.
   * \return Ok, or utl::IndexError::kOutOfRange if `column` lies off the display; the pixels are
   *         then left as they were.
   */
  static utl::Status ShiftColumnDown(byte column, bool rotate = false);
};

#endif  // WORDCLOCK_SRC_TRANSFORMATION_TRANSFORMATION_H_
