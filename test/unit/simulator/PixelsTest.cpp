// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * What the strip's pixels answer for an index past the strip.
 *
 * Every reader used to come in two forms, and the second one trusted its caller: it read the
 * buffer at whatever index it was handed. There is one form of each now, it checks, and what it
 * answers for an index that is not there is written down here rather than left to whatever sits
 * past the end. An unlit pixel is the answer, as it cannot be mistaken for one on the display.
 */

#include "Pixels.h"

#include <gtest/gtest.h>

#include "Display.h"
#include "test/support/clock_face.h"
#include "test/support/printers.h"
#include "utl/index_error.h"

namespace {

/*!
 * Test that the reads of a pixel one past the strip answer unlit in the plain and the dimmed form,
 * and that the checked form refuses it.
 */
TEST(PixelsTest, ReadsAPixelPastTheStripAsUnlit) {
  Pixels const& pixels{Pixels::GetInstance()};
  constexpr uint8_t kPastTheStrip{PIXELS_NUMBER_OF_PIXELS};

  Pixels::PixelType const unlit{pixels.GetPixel(kPastTheStrip)};
  EXPECT_TRUE((unlit.GetRed() == 0u) && (unlit.GetGreen() == 0u) && (unlit.GetBlue() == 0u))
      << "a pixel past the strip must read as unlit";

  // The dimmed form goes through the same reader, so it inherits the check rather than
  // having one of its own - and a dimmed black is still black.
  Pixels::PixelType const unlit_output{pixels.GetOutputPixel(kPastTheStrip)};
  EXPECT_TRUE((unlit_output.GetRed() == 0u) && (unlit_output.GetGreen() == 0u) &&
              (unlit_output.GetBlue() == 0u))
      << "and so must the dimmed copy of it";

  EXPECT_EQ(pixels.GetPixelAt(kPastTheStrip).status(), utl::IndexError::kOutOfRange)
      << "the checked form must still refuse it, as out of range";
}

/*!
 * Test that the writes of a pixel one past the strip are refused and change nothing: there is one
 * form of each, and a caller with nothing to do with the answer ignores it, so an index past the
 * end has to change nothing.
 */
TEST(PixelsTest, RefusesAWritePastTheStrip) {
  Display::GetInstance().Clear();
  PixelBufferType const before{ReadPixels()};

  EXPECT_EQ(
      Pixels::GetInstance().SetPixel(PIXELS_NUMBER_OF_PIXELS, Pixels::PixelType(255u, 255u, 255u)),
      utl::IndexError::kOutOfRange)
      << "a pixel past the strip must be refused as out of range";
  EXPECT_EQ(Pixels::GetInstance().ClearPixel(PIXELS_NUMBER_OF_PIXELS), utl::IndexError::kOutOfRange)
      << "and so must clearing one";
  EXPECT_TRUE(ArePixelsEqual(before, ReadPixels()))
      << "none of the refused writes may reach the strip";
}

}  // namespace
