// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The brightness curve, computed from its top doubling stored in flash.
 */

#include "GammaCorrection/gamma_correction.h"

#include <limits.h>

#include "utl/array.h"
#include "utl/bit.h"
#include "utl/flash_span.h"

/*
 * The implementation is the one from the article's discussion page, section "Sparsamere
 * Implementierung": https://www.mikrocontroller.net/articles/Diskussion:LED-Fading. Written for
 * ATtinys, so it needs neither a 256-entry table nor any multiplication:
 *
 * - The curve doubles every 16 steps, so 128 steps cover 8 doublings - from 1 to 255, the whole
 *   range of a byte. The setting is halved to those 128 steps first.
 * - Only the top doubling is stored: 16 values of 2^(7 + n/16) for n = 1..16, i.e. 133..255.
 *   Every lower doubling is the same 16 values shifted right, one bit per doubling. A step
 *   therefore picks its value with its low four bits and its shift with its upper three.
 * - That only closes if steps = values per doubling * doublings, and the doublings are the bits
 *   of the result: 128 = 16 * 8. The static_assert below holds it.
 */
namespace gamma_correction {
namespace {

using TopDoublingElementType = uint8_t;

constexpr uint8_t kValuesPerDoubling{16u};
constexpr uint8_t kNumberOfDoublings{sizeof(uint8_t) * CHAR_BIT};
constexpr uint8_t kNumberOfSteps{128u};

static_assert((kValuesPerDoubling * kNumberOfDoublings) == kNumberOfSteps,
              "gamma_correction: the steps must be exactly the stored doubling shifted through "
              "every bit of the result");

/*
 * 2^(7 + n/16) for n = 1..16, as published. The values lie up to 1 below the formula - 151
 * where it gives 152.2 - and are kept so: one 256th of a doubling is not something anybody sees.
 */
constexpr utl::array<TopDoublingElementType, kValuesPerDoubling> kTopDoublingTable PROGMEM{
    {133u, 139u, 145u, 151u, 158u, 165u, 172u, 180u, 188u, 196u, 205u, 214u, 224u, 234u, 244u,
     255u}};

TopDoublingElementType GetTopDoublingElement(uint8_t index) {
  return utl::flash_span<TopDoublingElementType>{kTopDoublingTable}[index];
}

// The top doubling needs no shift, each one below it one bit more.
constexpr uint8_t ToShift(uint8_t step) {
  return static_cast<uint8_t>((kNumberOfDoublings - 1u) - (step / kValuesPerDoubling));
}

// About 1.0443^Step - 2^(1/16) per step - from 1 at step 0 to 255 at step 127.
uint8_t ToExponential(uint8_t step) {
  return utl::Bit<TopDoublingElementType>::ShiftDown(
      GetTopDoublingElement(step % kValuesPerDoubling), ToShift(step));
}

constexpr uint8_t ToStep(uint8_t value_linear) { return static_cast<uint8_t>(value_linear / 2u); }

}  // namespace

uint8_t Correct(uint8_t value_linear) {
  /*
   * 0 to 0, everything else onto the curve: see the header for why 0 is answered apart rather
   * than by subtracting 1 from every result, which would take 255 down to 254 as well.
   */
  if (value_linear == 0u) {
    return 0u;
  }
  return ToExponential(ToStep(value_linear));
}

}  // namespace gamma_correction
