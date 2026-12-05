// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * The supply switch on a board built without one, which is every board so far: the core's own
 * cases run on the simulator, which has it fitted, so this is where the other answer is heard.
 * Both asks are refused under the code that says there is no switch, and the supply stays on,
 * as a bridged MOSFET has it.
 */
#include "Power.h"
#include "PowerError.h"
#include "platform/test/check.h"

int main() {
  Power& power = Power::GetInstance();

  if constexpr (Power::IsSwitchFitted()) {
    Check(true, "this board has the switch; the core's power cases cover it");
  } else {
    Check(power.SwitchSupplyOff() == PowerError::kNoSwitch && Power::IsSupplyOn(),
          "without a switch the supply is not asked off, and stays on");
    Check(power.SwitchSupplyOn() == PowerError::kNoSwitch, "nor asked on");
  }
  return Report();
}
