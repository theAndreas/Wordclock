// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Overlay/OverlaysTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_OVERLAY_OVERLAYSFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_OVERLAY_OVERLAYSFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include "Overlays.h"
#include "test/support/clock_face.h"

// The date overlay set to start every minute, and a start of it by its period.
class OverlaysTest : public testing::Test {
 protected:
  /*
   * Starts the date overlay by its period in `minute` of 10 o'clock, if it will, and says whether
   * it did; a show it started is ended again. Overlays acts once per second, so the second before
   * is passed through first.
   */
  static bool DateOverlayStartsIn(uint8_t minute) {
    Overlays& overlays{Overlays::GetInstance()};

    SetTime(10u, minute, 29u);
    overlays.Task();
    SetTime(10u, minute, 30u);
    overlays.Task();
    bool const started{overlays.GetState() == Overlays::OverlayType::StateType::kShow};
    overlays.Abort();
    return started;
  }

  static void ConfigureDateOverlayEveryMinute() {
    Overlays& overlays{Overlays::GetInstance()};

    overlays.SetDatePeriodInMinutes(1u);
    overlays.SetDateEnduranceInSeconds(10u);
    overlays.SetDateMonth(0u);
    overlays.SetDateDay(0u);
    overlays.SetDateValidInDays(0u);
    overlays.SetDateIsActive(true);
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_OVERLAY_OVERLAYSFIXTURE_H_
