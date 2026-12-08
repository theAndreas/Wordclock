// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * The supply switch on a board built without one, which is every board so far: the core's own
 * cases run on the simulator, which has it fitted, so this is where the other answer is heard.
 * Both asks are refused under the code that says there is no switch, and the supply stays on,
 * as a bridged MOSFET has it.
 */
#include <gtest/gtest.h>

#include "Power.h"
#include "PowerError.h"

TEST(PowerSwitchTest, ABoardWithoutTheSwitchRefusesBothAsks) {
  if constexpr (Power::IsSwitchFitted()) {
    GTEST_SKIP() << "this board has the switch; the core's power cases cover it";
  } else {
    Power& power{Power::GetInstance()};
    EXPECT_TRUE((power.SwitchSupplyOff() == PowerError::kNoSwitch) && Power::IsSupplyOn())
        << "without a switch the supply is not asked off, and stays on";
    EXPECT_EQ(power.SwitchSupplyOn(), PowerError::kNoSwitch) << "nor asked on";
  }
}
