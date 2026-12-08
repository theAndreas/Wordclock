// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The LED matrix as the firmware core sees it, see Pixels.h.
 */

#include "Pixels.h"

#include <stdint.h>

#include "PixelsError.h"
#include "WS2812.h"
#include "utl/array.h"
#include "utl/byte.h"

namespace {
constexpr uint16_t kFrameSize{PIXELS_NUMBER_OF_LEDS * Pixel::GetNumberOfColors()};

/*
 * The frame the interrupt reads from while it transmits. Separate from the pixel buffer
 * because the transmission outlives the call: the next tick may already be writing new
 * pixels while the previous frame is still going out, and sharing one buffer would put
 * half of each on the strip.
 */
utl::array<utl::byte, kFrameSize> frame_buffer{};

}  // namespace

/*
 * Lays the buffer out the way the strip reads it: green, red, blue - the WS2812's own
 * order, which is not the order the colour is written or spoken in. Spelled out per
 * component rather than copied wholesale, so a change to the pixel's internal layout cannot
 * silently swap two colours on the wire.
 */
void Pixels::FillFrameBuffer() const {
  // The check takes the writes through *target++ below for reads (clang-tidy 23).
  // NOLINTNEXTLINE(misc-const-correctness)
  utl::byte* target{frame_buffer.data()};

  /*
   * A pointer that walks the buffer: the same by position into it cost 98 bytes of flash, the
   * arithmetic of the position, through a span as through the array.
   */
  // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  for (uint_fast8_t index{0u}; index < PIXELS_NUMBER_OF_LEDS; index++) {
    PixelType const pixel{GetOutputPixel(index)};

    *target++ = static_cast<utl::byte>(pixel.GetGreen());
    *target++ = static_cast<utl::byte>(pixel.GetRed());
    *target++ = static_cast<utl::byte>(pixel.GetBlue());
  }
  // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
}

utl::Status Pixels::TransmitFrame() {
  FillFrameBuffer();

  return WS2812::GetInstance().Send(frame_buffer);
}

void Pixels::Init(uint8_t pin) {
  pin_ = pin;

  WS2812::GetInstance().Init();
  initialised_ = true;
}

utl::Status Pixels::Render() {
  /*
   * Before the dirty check, and the buffer is left marked on purpose: while the strip has
   * no supply nothing may reach DIN, and the supply coming back has to find a frame still
   * owed rather than a buffer that looks up to date.
   */
  if (output_suspended_) {
    return utl::Status::Ok();
  }

  if (!dirty_) {
    return utl::Status::Ok();
  }
  if (!initialised_) {
    return PixelsError::kNotInitialised;
  }
  /*
   * Not waited for, and the mark kept: a frame still on the wire means the previous tick's
   * is barely done, and this one goes out on the next tick. Blocking here would hold up the
   * clock; dropping it, as this did, left the strip on the frame before until something
   * else was drawn - the last step of an animation, say, until the next word change.
   */
  if (WS2812::GetInstance().IsBusy()) {
    return utl::Status::Ok();
  }

  utl::Status const result{TransmitFrame()};
  // Cleared even when the transmission failed, so a strip that does not take the frame
  // cannot turn every following tick into another failing attempt.
  dirty_ = false;

  return result;
}

/*
 * An instance method, though it reads no member: it is part of the interface the
 * firmware core calls through GetInstance(), and every backend - the simulator's
 * stand-ins included - offers it that way. Whether this backend's implementation
 * happens to need a member is its own detail, and answering the check would carry
 * that detail into the interface.
 */
// NOLINTBEGIN(readability-convert-member-functions-to-static)
bool Pixels::IsFrameOnTheWire() const { return WS2812::GetInstance().IsBusy(); }
// NOLINTEND(readability-convert-member-functions-to-static)

utl::Result<Pixels::PixelType> Pixels::GetPixelAt(uint8_t index) const {
  if (!IsIndexValid(index)) {
    return utl::IndexError::kOutOfRange;
  }
  return GetPixel(index);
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
  for (uint_fast8_t index{0u}; index < PIXELS_NUMBER_OF_LEDS; index++) {
    SetPixel(index, pixel);
  }
}

void Pixels::SetBrightness(uint8_t brightness, bool) {
  brightness_ = brightness;
  dirty_ = true;
}
