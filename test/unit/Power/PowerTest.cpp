// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The order the strip's supply is switched in, which is the whole of this feature.

#include "Power.h"

#include <gtest/gtest.h>

#include "Display.h"
#include "PowerSwitch.h"
#include "test/support/clock_face.h"
#include "test/support/fixtures/unit/Power/PowerFixture.h"
#include "test/support/printers.h"

namespace {
/*!
 * Test that the supply is cut only once the blanked frame is out: the point of the whole module.
 * The port must not drop while the blanked frame is still on its way, or the strip is left holding
 * a frame with no supply to latch it.
 *
 * - The ask to switch off: the strip dark, the supply still on, the data line not gated.
 * - A task before the frame was rendered: the supply kept.
 * - Rendered, then a task: the supply off, the data line gated.
 */
TEST_F(PowerTest, CutsTheSupplyOnlyOnceTheBlankedFrameIsOut) {
  Power& power{Power::GetInstance()};
  Display const& display{Display::GetInstance()};

  EXPECT_TRUE(Power::IsSupplyOn()) << "a running clock must have its strip powered";
  EXPECT_TRUE(IsAnyOutputPixelLit()) << "and must be putting something out";

  EXPECT_TRUE(power.SwitchSupplyOff().IsOk()) << "a fitted switch must accept being asked";
  EXPECT_FALSE(IsAnyOutputPixelLit()) << "the ask must darken the strip over the data line first";
  EXPECT_TRUE(Power::IsSupplyOn()) << "and must not have cut the supply yet";
  EXPECT_FALSE(display.IsOutputSuspended())
      << "nor gated the line the blanked frame still has to go out on";

  // The frame is only asked for at this point, not gone. A task here must find that out
  // rather than take the darkness for done.
  power.Task();
  EXPECT_TRUE(Power::IsSupplyOn())
      << "a task before the blanked frame was rendered must keep the supply";

  RenderOnce();
  power.Task();
  EXPECT_FALSE(Power::IsSupplyOn()) << "once the frame is off the wire the supply must go";
  EXPECT_TRUE(display.IsOutputSuspended()) << "and the data line must be gated behind it";
}

/*!
 * Test that switching on returns the supply before the data line: the same order as switching off,
 * backwards, and for the same diode, as the strip wants its rail before the first frame arrives,
 * not with it.
 *
 * - Down first, all the way: the supply off, the data line gated.
 * - The ask to switch on: the supply on, the data line still gated, nothing put out.
 * - The next task: the data line released, the display lit, the sequence idle, a redraw asked for.
 */
TEST_F(PowerTest, ReturnsTheSupplyBeforeTheDataLine) {
  Power& power{Power::GetInstance()};
  Display const& display{Display::GetInstance()};

  /* Down first, all the way, so that coming back up is what is being read. */
  power.SwitchSupplyOff();
  RenderOnce();
  power.Task();
  EXPECT_TRUE(!Power::IsSupplyOn() && display.IsOutputSuspended())
      << "the strip must be off and gated";

  EXPECT_TRUE(power.SwitchSupplyOn().IsOk()) << "a fitted switch must accept being asked back";
  EXPECT_TRUE(Power::IsSupplyOn()) << "the supply must come up on the ask";
  EXPECT_TRUE(display.IsOutputSuspended()) << "and the data line must stay gated for that tick";
  EXPECT_FALSE(IsAnyOutputPixelLit()) << "so nothing is put out while the rail is still settling";

  power.Task();
  EXPECT_FALSE(display.IsOutputSuspended()) << "the next task must release the line";
  EXPECT_TRUE(IsAnyOutputPixelLit()) << "and give the display back";
  EXPECT_EQ(power.GetState(), Power::StateType::kSupplyOn)
      << "which leaves the sequence idle again";

  // The strip forgot its registers with its supply, so the buffer has to be marked for a
  // redraw rather than trusted to still be up there.
  EXPECT_TRUE(display.IsDirty())
      << "coming back must ask for a redraw, not assume the strip kept the frame";
}

/*!
 * Test that disabling the display darkens the strip and leaves its supply on and its data line
 * free, and that enabling it lights it again. The two pairs of ids are not each other: ids 3 and
 * 4 darken a powered strip, the power ids cut its supply. Collapsing them would lose the only one
 * that saves any current.
 */
TEST_F(PowerTest, KeepsTheSupplyWhenTheDisplayIsDisabled) {
  Display& display{Display::GetInstance()};

  display.Disable();
  EXPECT_FALSE(IsAnyOutputPixelLit()) << "disabling the display must darken it";
  EXPECT_TRUE(Power::IsSupplyOn()) << "but must leave the strip powered";
  EXPECT_FALSE(display.IsOutputSuspended()) << "and must not gate the data line";

  display.Enable();
  EXPECT_TRUE(IsAnyOutputPixelLit()) << "and it must come back without the supply having moved";
}

/*!
 * Test that an ask for what is already the case is honoured, and that an ask is revocable
 * halfway, in either direction. The states in between are the ones a caller cannot see, so they
 * are the ones that have to behave.
 *
 * - On while on: honoured, no sequence started.
 * - Off, then on while blanking: straight back on, powered and lit.
 * - Off to the end, on, then off while settling: the port down again, the line still gated.
 */
TEST_F(PowerTest, HonoursARepeatedAskAndRevokesOneHalfway) {
  Power& power{Power::GetInstance()};
  Display const& display{Display::GetInstance()};

  // Asked for what is already the case. Honoured rather than refused: twice off means the
  // same as once off, and a caller with no readback would have nothing to do with a no.
  EXPECT_TRUE(power.SwitchSupplyOn().IsOk())
      << "asking for a supply that is already on must be honoured";
  EXPECT_EQ(power.GetState(), Power::StateType::kSupplyOn) << "and must not start a sequence";

  // Changed mind while the blanked frame is still going out. The supply never went, so
  // there is nothing to bring up - only the darkness to undo.
  power.SwitchSupplyOff();
  EXPECT_EQ(power.GetState(), Power::StateType::kBlanking)
      << "the ask must put the sequence into blanking";
  EXPECT_TRUE(power.SwitchSupplyOn().IsOk()) << "and must be revocable while it is still there";
  EXPECT_EQ(power.GetState(), Power::StateType::kSupplyOn)
      << "which takes the sequence straight back";
  EXPECT_TRUE(Power::IsSupplyOn() && IsAnyOutputPixelLit())
      << "with the strip powered and lit again";

  // Changed mind the other way, while the rail is settling. The line is still gated there,
  // so the strip is dark already and the port can go straight back down.
  power.SwitchSupplyOff();
  RenderOnce();
  power.Task();
  power.SwitchSupplyOn();
  EXPECT_EQ(power.GetState(), Power::StateType::kSettling)
      << "the ask back must settle rather than finish";
  EXPECT_TRUE(power.SwitchSupplyOff().IsOk()) << "and must itself be revocable";
  EXPECT_FALSE(Power::IsSupplyOn()) << "which drops the port again";
  EXPECT_TRUE(display.IsOutputSuspended())
      << "with the line still gated, as it never stopped being";
}

}  // namespace
