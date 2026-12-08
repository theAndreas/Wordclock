// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// Runs the core's tests, from the state the firmware starts drawing in.

#include <gtest/gtest.h>

#include <cstdlib>
#include <iostream>

#include "Display.h"
#include "sim/Storage.h"

/*
 * GoogleTest's own main, with two steps before it. The brightness is applied once, as the
 * firmware's first task applies it before anything is drawn: until then the display has no
 * dimmed colour (Display's applied_brightness_ says why), and a clock face drawn in that state
 * changes colour on the next task - which no clock ever shows, and which every case that
 * compares a face before and after a task would take for a fault. And the store is emptied:
 * it is a file in the working directory, which a case that saves leaves behind for the next
 * process, and for the next run. Each case runs in a process of its own under ctest, so each
 * starts here.
 */
int main(int argc, char** argv) {
  testing::InitGoogleTest(&argc, argv);

  if (!Storage::GetInstance().Clear().IsOk()) {
    std::cerr << "the store in the working directory could not be emptied\n";
    return EXIT_FAILURE;
  }
  Display::GetInstance().ApplyBrightness();
  return RUN_ALL_TESTS();
}
