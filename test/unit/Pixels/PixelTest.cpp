// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// Where a pixel keeps the channels of its colour.

#include "Pixel.h"

#include <gtest/gtest.h>

#include "test/support/printers.h"

namespace {

/*!
 * Test that each channel lands where its getter reads, set by the constructor, by `SetPixel()` or
 * channel by channel. It guards a swap that this simulator cannot show: `Pixel` keeps its channels
 * in the WS2812 wire order rather than in argument order, so a constructor that filled the raw
 * array positionally put red where `GetRed()` does not look. Every colour built that way so far was
 * grey or black, which hides it, and the window renders brightness rather than hue, which hides it
 * again - it would first have appeared on the strip.
 */
TEST(PixelTest, PlacesEachChannelWhereItsGetterReads) {
  Pixel const color{10u, 20u, 30u};

  EXPECT_EQ(color.GetRed(), 10u) << "the first constructor argument must be red";
  EXPECT_EQ(color.GetGreen(), 20u) << "the second constructor argument must be green";
  EXPECT_EQ(color.GetBlue(), 30u) << "the third constructor argument must be blue";

  Pixel assigned;
  assigned.SetPixel(10u, 20u, 30u);
  EXPECT_TRUE((assigned.GetRed() == color.GetRed()) && (assigned.GetGreen() == color.GetGreen()) &&
              (assigned.GetBlue() == color.GetBlue()))
      << "setPixel and the constructor must place the channels alike";

  Pixel individual;
  individual.SetRed(10u);
  individual.SetGreen(20u);
  individual.SetBlue(30u);
  EXPECT_TRUE((individual.GetRed() == color.GetRed()) &&
              (individual.GetGreen() == color.GetGreen()) &&
              (individual.GetBlue() == color.GetBlue()))
      << "the per-channel setters must place the channels alike";
}

}  // namespace
