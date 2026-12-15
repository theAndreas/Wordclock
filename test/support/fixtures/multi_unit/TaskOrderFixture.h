// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/multi_unit/TaskOrderTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_MULTI_UNIT_TASKORDERFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_MULTI_UNIT_TASKORDERFIXTURE_H_

#include <gtest/gtest.h>

#include "Scheduler.h"

// A tick that runs every task, which the tests of their order share.
class TaskOrderTest : public testing::Test {
 protected:
  /*
   * One tick of a fresh scheduler, for the tests of the order of the tasks within a tick, which
   * TriggerTasks() gives a reason for at each place it matters. Every task is due on a
   * scheduler's first tick, so a single Task() runs every one of them in that order, and nothing
   * but the order decides which of them sees what the other did.
   */
  static void TickAll() {
    Scheduler scheduler;
    scheduler.Task();
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_MULTI_UNIT_TASKORDERFIXTURE_H_
