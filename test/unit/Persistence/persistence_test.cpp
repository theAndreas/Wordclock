// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What survives a restart, and what a reset puts back.

#include "Persistence/persistence.h"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <string_view>
// Google keeps it out of production code; here it is the one portable way to make a directory.
#include <filesystem>  // NOLINT(build/c++17)

#include "Animations.h"
#include "Clock.h"
#include "Display.h"
#include "Illuminance.h"
#include "NightSwitch.h"
#include "Overlays.h"
#include "PersistenceError.h"
#include "Pixels.h"
#include "Showpiece.h"
#include "StorageError.h"
#include "sim/Storage.h"
#include "test/support/fixtures/unit/Persistence/persistence_fixture.h"
#include "test/support/printers.h"
#include "utl/byte.h"
#include "utl/span.h"
#include "utl/utility.h"

namespace {
/*!
 * Test that the whole persistence path works on the store the simulator really writes to. It
 * clears the store afterwards, so that a second run starts where this one did.
 *
 * - An empty store: nothing is restored.
 * - A blob of no bytes or of too many, and a store that will not open: refused.
 * - The settings saved, set away and loaded: every one comes back.
 * - Nothing changed since: nothing is written.
 * - A damaged checksum: the blob is refused and the settings are left alone.
 */
TEST_F(PersistenceTest, SavesAndRestoresOnTheRealStore) {
  Storage& storage{Storage::GetInstance()};
  Display& display{Display::GetInstance()};
  Clock& clock{Clock::GetInstance()};

  EXPECT_TRUE(storage.Clear().IsOk()) << "clearing an empty store must succeed";
  EXPECT_EQ(persistence::Load(), StorageError::kNotFound)
      << "an empty store must report that nothing was restored";

  /* What the store refuses before it opens anything. */
  std::array<utl::byte, Storage::kCapacity + 1u> blob{};
  EXPECT_TRUE((storage.Write(utl::span<utl::byte const>{}) == StorageError::kInvalidBlob) &&
              (storage.Write(utl::span<utl::byte const>{blob.data(), blob.size()}) ==
               StorageError::kInvalidBlob))
      << "a blob of no bytes, or of more than the store holds, must not be written";
  EXPECT_TRUE(
      (storage.Read(utl::span<utl::byte>{}) == StorageError::kInvalidBlob) &&
      (storage.Read(utl::span<utl::byte>{blob.data(), blob.size()}) == StorageError::kInvalidBlob))
      << "nor be read";
  EXPECT_EQ(persistence::Load(), StorageError::kNotFound)
      << "and none of it may have reached the store";

  // A directory where the file goes is a store that will not open for writing, on every host.
  EXPECT_TRUE(
      std::filesystem::create_directory(STORAGE_FILE_NAME) &&
      (storage.Write(utl::span<utl::byte const>{blob.data(), 1u}) == StorageError::kUnavailable))
      << "a store that cannot be opened must say so";
  EXPECT_TRUE(std::filesystem::remove(STORAGE_FILE_NAME))
      << "the test must take its directory away";

  display.SetColor(10u, 20u, 30u);
  display.SetBrightness(123u);
  display.SetBrightnessUseGammaCorrection(true);
  clock.SetMode(Clock::ModeType::kSchwaben);
  Animations::GetInstance().SetTaskCycle(Animations::AnimationIdType::kNone, 42u);
  Illuminance::GetInstance().SetCalibrationValuesMaxValue(4321u);

  persistence::Task();

  /* Away from every stored value, so a restore that did nothing cannot pass. */
  display.SetColor(1u, 2u, 3u);
  display.SetBrightness(7u);
  display.SetBrightnessUseGammaCorrection(false);
  clock.SetMode(Clock::ModeType::kWessi);
  Animations::GetInstance().SetTaskCycle(Animations::AnimationIdType::kNone, 1u);
  Illuminance::GetInstance().SetCalibrationValuesMaxValue(1u);

  EXPECT_TRUE(persistence::Load().IsOk()) << "a stored configuration must be restored";
  EXPECT_TRUE((display.GetColorRed() == 10u) && (display.GetColorGreen() == 20u) &&
              (display.GetColorBlue() == 30u))
      << "the colour must come back";
  EXPECT_EQ(display.GetBrightness(), 123u) << "the brightness must come back";
  EXPECT_TRUE(display.GetBrightnessUseGammaCorrection())
      << "the gamma correction switch must come back";
  EXPECT_EQ(clock.GetMode(), Clock::ModeType::kSchwaben) << "the clock mode must come back";
  EXPECT_EQ(Animations::GetInstance().GetTaskCycle(Animations::AnimationIdType::kNone), 42u)
      << "an animation speed must come back";
  EXPECT_EQ(Illuminance::GetInstance().GetCalibrationValuesMaxValue(), 4321u)
      << "the sensor calibration must come back";

  // Nothing changed since that restore, so nothing may be written - which is the whole
  // reason there is no dirty flag to forget.
  EXPECT_TRUE(storage.Clear().IsOk()) << "clearing a written store must succeed";
  persistence::Task();
  EXPECT_EQ(persistence::Load(), StorageError::kNotFound)
      << "an unchanged configuration must not have been written";

  /* And a blob whose checksum no longer fits must be refused rather than applied. */
  display.SetColor(11u, 22u, 33u);
  persistence::Task();
  EXPECT_TRUE(DamageStoredChecksum()) << "the test must be able to damage the stored blob";
  display.SetColor(4u, 5u, 6u);
  EXPECT_EQ(persistence::Load(), PersistenceError::kInvalidFormat)
      << "a blob with a wrong checksum must be refused as not of the format";
  EXPECT_EQ(display.GetColorRed(), 4u) << "a refused blob must leave the settings alone";
}

/*!
 * Test that the two switches that are off on a fresh clock are stored while they are on: a
 * switch stored as off whatever its state would pass every case that leaves it at its default.
 *
 * - Both switched on and saved: the store must take them.
 * - Both switched off and loaded: both must come back on.
 */
TEST_F(PersistenceTest, SavesTheSwitchesThatAreOn) {
  Display& display{Display::GetInstance()};
  NightSwitch& night_switch{NightSwitch::GetInstance()};
  bool const automatic_before{display.GetBrightnessUseAutomatic()};
  bool const night_before{night_switch.GetIsActive()};

  display.SetBrightnessUseAutomatic(true);
  night_switch.SetIsActive(true);
  EXPECT_TRUE(persistence::Save().IsOk()) << "saving must write the configuration";

  display.SetBrightnessUseAutomatic(false);
  night_switch.SetIsActive(false);
  EXPECT_TRUE(persistence::Load().IsOk()) << "what was saved must come back";
  EXPECT_TRUE(display.GetBrightnessUseAutomatic()) << "the automatic brightness must come back on";
  EXPECT_TRUE(night_switch.GetIsActive()) << "and so must the night switch";

  display.SetBrightnessUseAutomatic(automatic_before);
  night_switch.SetIsActive(night_before);
}

/*!
 * Test that the favourites are stored one bit per animation, the first and the last id's bit
 * among them, so that each id stored comes back as it was.
 *
 * - Every other animation taken out, the first and the last among them, and saved: the store
 *   must take the favourites.
 * - All made favourites again and loaded: exactly those taken out must be out again.
 */
TEST_F(PersistenceTest, SavesWhichAnimationsAreFavourites) {
  Animations& animations{Animations::GetInstance()};
  constexpr uint8_t kFirstId{utl::to_underlying(Animations::AnimationIdType::kNone) + 1u};

  for (uint_fast8_t id{kFirstId}; id < Animations::kNumberOfAnimations; id++) {
    bool const is_favourite{(id % 2u) == 0u};
    EXPECT_TRUE(
        animations.SetFavourite(static_cast<Animations::AnimationIdType>(id), is_favourite).IsOk())
        << "animation " << static_cast<unsigned>(id) << " must take its flag";
  }
  EXPECT_TRUE(persistence::Save().IsOk()) << "saving must write the favourites";

  animations.ResetToDefaults();
  EXPECT_TRUE(persistence::Load().IsOk()) << "the stored favourites must come back";
  for (uint_fast8_t id{kFirstId}; id < Animations::kNumberOfAnimations; id++) {
    EXPECT_EQ(animations.IsFavourite(static_cast<Animations::AnimationIdType>(id)), (id % 2u) == 0u)
        << "animation " << static_cast<unsigned>(id) << " must keep its flag";
  }

  animations.ResetToDefaults();
}

/*!
 * Test that the showpiece overlay is stored whole, its time of the day among it, and that a reset
 * gives it back what a new clock has: on, for 1 January at 0:00.
 *
 * - Set away from the defaults, switched off and saved, then reset in place: the load must bring
 *   every value back.
 * - A reset: the new clock's settings.
 */
TEST_F(PersistenceTest, SavesTheShowpieceOverlay) {
  Overlays& overlays{Overlays::GetInstance()};

  EXPECT_TRUE(overlays.SetShowpieceHour(21u).IsOk() && overlays.SetShowpieceMinute(34u).IsOk() &&
              overlays.SetShowpieceEnduranceInSeconds(56u).IsOk())
      << "the values must be valid ones";
  overlays.SetShowpieceMonth(7u);
  overlays.SetShowpieceDay(8u);
  overlays.SetShowpieceValidInDays(9u);
  overlays.SetShowpieceSpeed(10u);
  EXPECT_TRUE(overlays.SetShowpiecePiece(Showpiece::PieceType::kHeartbeat).IsOk())
      << "it must be a piece";
  overlays.SetShowpieceIsActive(false);
  EXPECT_TRUE(persistence::Save().IsOk()) << "saving must write the overlay";

  overlays.ResetToDefaults();
  EXPECT_TRUE(persistence::Load().IsOk()) << "what was saved must come back";
  EXPECT_TRUE((overlays.GetShowpieceHour() == 21u) && (overlays.GetShowpieceMinute() == 34u))
      << "the time of the day";
  EXPECT_TRUE((overlays.GetShowpieceMonth() == 7u) && (overlays.GetShowpieceDay() == 8u))
      << "the date";
  EXPECT_EQ(overlays.GetShowpieceValidInDays(), 9u) << "how long the date stays valid";
  EXPECT_EQ(overlays.GetShowpieceEnduranceInSeconds(), 56u) << "the endurance";
  EXPECT_EQ(overlays.GetShowpieceSpeed(), 10u) << "the speed";
  EXPECT_EQ(overlays.GetShowpiecePiece(), Showpiece::PieceType::kHeartbeat) << "the piece";
  EXPECT_FALSE(overlays.GetShowpieceIsActive()) << "and that it is off";

  EXPECT_TRUE(persistence::Reset().IsOk()) << "resetting must empty the store";
  EXPECT_TRUE((overlays.GetShowpieceHour() == 0u) && (overlays.GetShowpieceMinute() == 0u) &&
              (overlays.GetShowpieceMonth() == 1u) && (overlays.GetShowpieceDay() == 1u))
      << "a reset must bring back the turn of the year";
  EXPECT_TRUE(overlays.GetShowpieceIsActive()) << "and switch it on";
}

/*!
 * Test that the two procedures that reach the store directly save at once and reset to the
 * factory settings. What they are for is what Task() cannot do: write before the plug is pulled
 * rather than within the next period, and get a clock back to what it left the factory as
 * without erasing its flash over USB.
 *
 * - The settings saved, changed and loaded: what was saved comes back.
 * - The overlays saved, changed and loaded: every one comes back, the text whole.
 * - A reset: every setting is back at its default, and the next task leaves the store empty.
 */
TEST_F(PersistenceTest, SavesAtOnceAndResetsToTheFactorySettings) {
  Display& display{Display::GetInstance()};
  Clock& clock{Clock::GetInstance()};

  display.SetColor(1u, 2u, 3u);
  clock.SetMode(Clock::ModeType::kOssi);
  clock.SetShowItIsPermanently(false);
  EXPECT_TRUE(persistence::Save().IsOk()) << "saving must write the configuration";

  display.SetColor(9u, 9u, 9u);
  clock.SetShowItIsPermanently(true);
  EXPECT_TRUE(persistence::Load().IsOk()) << "what was saved must come back";
  EXPECT_EQ(display.GetColorRed(), 1u) << "and it must be what was saved";
  EXPECT_FALSE(clock.GetShowItIsPermanently()) << "including the it is rule";

  /*
   * The overlays, which used to be the one configured thing a power cut took away. The
   * text goes through the store as a whole buffer, so a shorter one written after a
   * longer one must not leave the tail of the longer behind.
   */
  Overlays& overlays{Overlays::GetInstance()};

  // The setters that answer a status are given values they take; what is saved is checked below.
  overlays.SetTextText("Herzlichen Glueckwunsch", 24u);
  static_cast<void>(overlays.SetTextPeriodInMinutes(17u));
  static_cast<void>(overlays.SetTextEnduranceInSeconds(9u));
  overlays.SetTextMonth(7u);
  overlays.SetTextDay(23u);
  overlays.SetTextValidInDays(3u);
  overlays.SetTextSpeed(4u);
  static_cast<void>(overlays.SetTextFont(Text::FontType::kFont5x8));
  overlays.SetTextIsActive(true);
  static_cast<void>(overlays.SetDatePeriodInMinutes(5u));
  overlays.SetDateIsActive(true);

  EXPECT_TRUE(persistence::Save().IsOk()) << "saving must write the overlays too";

  overlays.SetTextText("x", 2u);
  // Values the setters take, as above.
  static_cast<void>(overlays.SetTextPeriodInMinutes(1u));
  overlays.SetTextMonth(0u);
  overlays.SetTextSpeed(1u);
  static_cast<void>(overlays.SetTextFont(Text::FontType::kFont10x10));
  overlays.SetTextIsActive(false);
  overlays.SetDateIsActive(false);

  EXPECT_TRUE(persistence::Load().IsOk()) << "the stored overlays must come back";
  EXPECT_EQ(std::string_view{overlays.GetTextText()}, "Herzlichen Glueckwunsch")
      << "the overlay text must come back whole";
  EXPECT_EQ(overlays.GetTextPeriodInMinutes(), 17u) << "and its period";
  EXPECT_EQ(overlays.GetTextEnduranceInSeconds(), 9u) << "and its endurance";
  EXPECT_TRUE((overlays.GetTextMonth() == 7u) && (overlays.GetTextDay() == 23u)) << "and its date";
  EXPECT_EQ(overlays.GetTextValidInDays(), 3u) << "and how long that date stays valid";
  EXPECT_EQ(overlays.GetTextSpeed(), 4u) << "and its speed";
  EXPECT_EQ(overlays.GetTextFont(), Text::FontType::kFont5x8) << "and its font";
  EXPECT_TRUE(overlays.GetTextIsActive()) << "and whether it is switched on";
  EXPECT_TRUE((overlays.GetDatePeriodInMinutes() == 5u) && overlays.GetDateIsActive())
      << "a second overlay must not have been read out of the first one's slot";

  EXPECT_TRUE(persistence::Reset().IsOk()) << "resetting must empty the store";
  EXPECT_TRUE(std::string_view{overlays.GetTextText()}.empty())
      << "the reset must empty the overlay text";
  EXPECT_TRUE((overlays.GetTextPeriodInMinutes() == 1u) && (overlays.GetTextSpeed() == 1u))
      << "the reset must put the overlay settings back";
  EXPECT_TRUE(!overlays.GetTextIsActive() && !overlays.GetDateIsActive())
      << "the reset must switch the text overlays off again";
  EXPECT_TRUE((display.GetColorRed() == 255u) && (display.GetColorGreen() == 255u) &&
              (display.GetColorBlue() == 255u))
      << "the reset must put the colour back to white";
  EXPECT_EQ(display.GetBrightness(), 255u) << "the reset must put the brightness back";
  // Qualified because the macro expands to the bare enumerator, and asked through the
  // macro rather than through the mode it happens to name today.
  EXPECT_EQ(clock.GetMode(), Clock::CLOCK_INITIAL_MODE) << "the reset must put the clock mode back";
  EXPECT_EQ(Animations::GetInstance().GetAnimation(), Animations::AnimationIdType::kNone)
      << "the reset must deselect the animation";

  // The store stays empty rather than being refilled with the defaults on the next
  // period - an empty store is what a clock that was never configured has.
  persistence::Task();
  EXPECT_EQ(persistence::Load(), StorageError::kNotFound)
      << "the task after a reset must leave the store empty";
}

}  // namespace
