// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The snake's life from its start.

#include "AnimationSnake.h"

#include <gtest/gtest.h>

#include "Animation.h"
#include "test/support/printers.h"

namespace {

/*!
 * Test that a fresh snake starts idle: a snake in automatic storage, whose destructor the
 * long-lived animation pool does not call during a normal firmware run.
 */
TEST(AnimationSnakeTest, StartsIdle) {
  AnimationSnake snake;
  snake.Init();
  EXPECT_EQ(snake.GetState(), Animation::StateType::kIdle)
      << "a fresh snake animation must be idle";
}

}  // namespace
