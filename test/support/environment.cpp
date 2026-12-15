// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The state the firmware starts drawing in, set up before every test program's tests.

#include <gtest/gtest.h>

#include "Display.h"
#include "sim/Storage.h"

namespace {

/*
 * Two steps before the first test. The store is emptied: it is a file in the working directory,
 * which a test that saves leaves behind for the next process, and for the next run. And the
 * brightness is applied once, as the firmware's first task applies it before anything is drawn:
 * until then the display has no dimmed colour (Display's applied_brightness_ says why), and a
 * clock face drawn in that state changes colour on the next task - which no clock ever shows, and
 * which every test that compares a face before and after a task would take for a fault. An
 * environment rather than a main() of its own, as each test program links GoogleTest's.
 */
class StartingState final : public testing::Environment {
 public:
  void SetUp() override {
    ASSERT_TRUE(Storage::GetInstance().Clear().IsOk())
        << "the store in the working directory could not be emptied";
    Display::GetInstance().ApplyBrightness();
  }
};

/*
 * M-1: GoogleTest takes the environment by a pointer it deletes when the program ends. M-2: it is
 * registered before main(), the one place besides main() itself where GoogleTest takes it; an
 * allocation that throws there ends the program before its first test, as a failed set-up should.
 */
// NOLINTNEXTLINE(cppcoreguidelines-owning-memory,bugprone-throwing-static-initialization,cert-err58-cpp)
testing::Environment* const kStartingState{testing::AddGlobalTestEnvironment(new StartingState)};

}  // namespace
