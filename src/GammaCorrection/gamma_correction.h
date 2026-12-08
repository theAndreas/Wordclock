// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Maps a linear brightness setting onto an exponential curve, so that equal steps of the
 *        setting look like equal steps of light.
 *
 * The eye answers light roughly logarithmically (Weber-Fechner): going from 10 to 20 looks like as
 * big a step as going from 100 to 200. A brightness that reaches the LEDs linearly therefore seems
 * to rise quickly at the bottom and then hardly change across the upper half of the setting. An
 * exponential curve in front of the LEDs undoes that. The background, including why exponential
 * rather than a power curve is good enough for LEDs, is the article
 * https://www.mikrocontroller.net/articles/LED-Fading.
 *
 * Despite its name this is that exponential curve, not a gamma (power) curve. How it is computed
 * without a table of 256 entries and without a multiplication is written beside the code.
 *
 * Properties worth knowing before changing anything:
 *
 * - 0 maps to 0. The exponential itself never reaches zero - the lowest step is 1 - and the source
 *   recommends exactly this answer for it: at a setting of 0 the LEDs are to get 0, not the
 *   faintest light. It is also what an uncorrected setting of 0 hands on; whether the display
 *   then goes dark is decided after this, not here.
 * - The bottom is coarse. The settings 1..31 all give 1 and up to 63 give at most 3: 8 bits have
 *   nothing between 0, 1 and 2 to offer, so a curve that is exponential all the way down has to
 *   repeat itself there. The source calls 128 steps on 8 bits "verschwenderisch" for that reason.
 * - The middle is dark: half the setting gives 16 of 255, about 6 %. That is the base of the
 *   curve, 256 over the whole range, fixed by the shift trick. The article suggests a base
 *   between 10 and 100 and says it takes trying out; a flatter curve would need a different
 *   table.
 */

#ifndef WORDCLOCK_SRC_GAMMACORRECTION_GAMMA_CORRECTION_H_
#define WORDCLOCK_SRC_GAMMACORRECTION_GAMMA_CORRECTION_H_

#include "Arduino.h"

/*!
 * \brief The brightness curve: maps a linear brightness setting onto an exponential curve, so that
 *        equal steps of the setting look like equal steps of light.
 *
 * Despite its name it is an exponential curve, not a gamma (power) curve; the file says why.
 */
namespace gamma_correction {

/*!
 * \brief Returns the brightness for the LEDs that the linear setting `value_linear` stands for.
 *
 * 0 gives 0, every other setting a point of the curve: the setting is halved to one of 128
 * steps, which give 1 to 255. So 1 to 31 all give 1, and 254 and 255 both give 255.
 *
 * \param[in] value_linear The brightness setting, 0 to 255.
 * \return The brightness for the LEDs: 0 for a setting of 0, 1 to 255 for every other.
 */
uint8_t Correct(uint8_t value_linear);

}  // namespace gamma_correction

#endif  // WORDCLOCK_SRC_GAMMACORRECTION_GAMMA_CORRECTION_H_
