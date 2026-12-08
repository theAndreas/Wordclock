// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The pixel buffer of the simulator, in place of the LED strip.
 */

#include "sim/Pixels.h"

utl::Result<Pixels::PixelType> Pixels::GetPixelAt(uint8_t index) const {
  if (!IsIndexValid(index)) {
    return utl::IndexError::kOutOfRange;
  }
  return pixel_buffer_[ToRow(index)][ToColumn(index)];
}

Pixels::PixelType Pixels::GetPixel(uint8_t index) const {
  // An index that is not on the strip has no pixel, and an unlit one is the answer no
  // caller can mistake for an LED that is on.
  if (!IsIndexValid(index)) {
    return PixelType{};
  }

  return pixel_buffer_[ToRow(index)][ToColumn(index)];
}

utl::Status Pixels::SetPixel(uint8_t index, PixelType pixel) {
  if (!IsIndexValid(index)) {
    return utl::IndexError::kOutOfRange;
  }

  pixel_buffer_[ToRow(index)][ToColumn(index)] = pixel;
  dirty_ = true;
  return utl::Status::Ok();
}

utl::Status Pixels::SetPixel(uint8_t index, uint8_t red, uint8_t green, uint8_t blue) {
  return SetPixel(index, PixelType(red, green, blue));
}

void Pixels::SetPixels(PixelType pixel) {
  for (auto& row : pixel_buffer_) {
    for (PixelType& slot : row) {
      slot = pixel;
    }
  }
  dirty_ = true;
}

void Pixels::SetBrightness(uint8_t brightness, bool /*gamma_correction*/) {
  /*
   * Master output on and off, driven by EnablePixels() and DisablePixels(). The
   * buffer is left alone, so switching back on restores the picture without having to
   * copy it away first.
   */
  brightness_ = brightness;
  dirty_ = true;
}
