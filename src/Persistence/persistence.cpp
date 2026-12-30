// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Keeps the configuration across a restart.
 *
 * Holds the stored format: which settings it covers, how they are laid out, and how a blob that
 * does not belong to this build is recognised.
 */

#include "Persistence/persistence.h"

#include <string.h>

#include "Animations.h"
#include "Clock.h"
#include "ColorCycle.h"
#include "Communication/string_tools.h"
#include "Display.h"
#include "Illuminance.h"
#include "NightSwitch.h"
#include "OverlayText.h"
#include "Overlays.h"
#include "PersistenceError.h"
#include "Showpiece.h"
#include "Storage.h"
#include "Text.h"
#include "utl/array.h"
#include "utl/bitset.h"
#include "utl/byte.h"
#include "utl/span.h"
#include "utl/utility.h"

namespace persistence {
namespace {
/*
 * What one text overlay carries, which is the same set for all three - the base class owns it,
 * and only the text overlay adds anything on top. Every member is a byte, so this nests
 * into the struct below without disturbing its alignment.
 */
struct OverlaySettingsType {
  uint8_t period_in_minutes;
  uint8_t endurance_in_seconds;
  uint8_t month;
  uint8_t day;
  uint8_t valid_in_days;
  uint8_t speed;
  uint8_t font;
  uint8_t is_active;
};

// The showpiece overlay's own, which has a time of the day in place of a period and no font.
struct ShowpieceSettingsType {
  uint8_t endurance_in_seconds;
  uint8_t month;
  uint8_t day;
  uint8_t valid_in_days;
  uint8_t hour;
  uint8_t minute;
  uint8_t speed;
  uint8_t piece;
  uint8_t is_active;
};

/*
 * All three slots exist whether or not the build compiles the overlays in. Overlays'
 * own OverlayIdType is conditional and would have been the obvious index, which is
 * exactly why it is not used here: a layout that changed with OVERLAYS_SUPPORT_* would
 * let two builds write mutually unreadable blobs under the same version number, and the
 * version is the only thing that says which layout a blob has.
 */
constexpr uint8_t kNumberOfOverlaySlots{3u};
constexpr uint8_t kOverlaySlotDate{0u};
constexpr uint8_t kOverlaySlotTemperature{1u};
constexpr uint8_t kOverlaySlotText{2u};

/*
 * The two-byte fields come first and all behind them are bytes, so the struct needs no
 * padding between its members and its layout follows from the declaration rather than from
 * the compiler's alignment rules. What padding remains at the end is covered by
 * zero-initialising every instance, which the checksum and the comparison both depend on.
 */
struct SettingsType {
  uint16_t magic;
  uint16_t illuminance_calibration_max;
  uint16_t illuminance_calibration_min;

  uint8_t version;
  uint8_t colour_red;
  uint8_t colour_green;
  uint8_t colour_blue;
  uint8_t brightness;
  // uint8_t rather than bool: what a bool occupies in a stored blob is not worth relying
  // on, and the conversion is one comparison.
  uint8_t brightness_use_automatic;
  uint8_t brightness_use_gamma_correction;
  uint8_t clock_mode;
  uint8_t clock_show_it_is_permanently;
  uint8_t animations_mode;
  uint8_t animation_id;
  // A bit per animation id, kept in bytes, so it grows with the animations as the speeds do.
  utl::bitset<Animations::kNumberOfAnimations> animation_favourites;
  utl::array<uint8_t, Animations::kNumberOfAnimations> animation_task_cycles;
  utl::array<OverlaySettingsType, kNumberOfOverlaySlots> overlays;
  /*
   * The text overlay's own, and the only variable-length thing here - stored at its full
   * buffer size rather than length-prefixed, so the struct stays one fixed block that
   * memcmp and the checksum walk without knowing anything about its contents.
   */
  utl::array<char, OVERLAY_TEXT_TEXT_SIZE> overlay_text;
  ShowpieceSettingsType overlay_showpiece;

  uint8_t night_switch_is_active;
  uint8_t night_switch_start_hour;
  uint8_t night_switch_start_minute;
  uint8_t night_switch_end_hour;
  uint8_t night_switch_end_minute;
  uint8_t night_switch_brightness;

  /*
   * The cycle's two settings, and deliberately not its hue: this blob is written whenever
   * it differs from the live settings, so a stored hue would be one flash write per step
   * of the wheel - a few hundred thousand a day on a part rated for a hundred thousand
   * cycles. Where the wheel had got to matters to nobody after a restart.
   */
  uint8_t color_cycle_is_active;
  uint8_t color_cycle_task_cycle;

  uint8_t checksum;
};

// 'W' and 'C'. Together with the version it tells a blob of this format from whatever
// else a store might hand back.
constexpr uint16_t kSettingsMagic{0x5743u};
/*
 * Raised whenever the struct above changes, which is what makes a blob written by another
 * build recognisable rather than read as this one. A raised version throws the stored
 * settings away on the next start - there is no converting an old blob into a new one
 * here, and a clock that comes up on its defaults says so more clearly than one that comes
 * up with a field read out of the wrong offset.
 *   1  the first format
 *   2  the "it is" rule, which used to be a compile-time switch
 *   3  the three overlays and the text overlay's text
 *   4  the night switch
 *   5  the colour cycle
 *   6  the favourites in 32 bits, room for more than fifteen animations
 *   7  the morph animation, a speed more
 *   8  the crossfade animation, a speed more
 *   9  the dissolve animation, a speed more
 *  10  the ripple animation, a speed more
 *  11  the spiral animation, a speed more
 *  12  the reels animation, a speed more
 *  13  the reading animation, a speed more
 *  14  the radar animation, a speed more
 *  15  the curtain animation, a speed more
 *  16  the blinds animation, a speed more
 *  17  the sand animation, a speed more
 *  18  the life animation, a speed more
 *  19  the decode animation, a speed more
 *  20  the swarm animation, a speed more
 *  21  the favourites in a bit per animation, however many there are
 *  22  the showpiece overlay
 *  23  the piece it shows
 */
constexpr uint8_t kSettingsVersion{23u};

static_assert(sizeof(SettingsType) <= Storage::kCapacity,
              "Persistence: the settings no longer fit the store, please raise STORAGE_CAPACITY on "
              "every platform");

/*
 * What was last written, so Task() can tell a changed setting from an unchanged one
 * without anything having to report the change. Kept here rather than as a member so the
 * format stays out of the header.
 */
SettingsType last_saved{};

// The settings as the bytes the store keeps, padding included. A byte may alias any object, and
// the settings are a struct of plain values that the store copies back as they were.
utl::span<utl::byte const> AsBlob(SettingsType const& settings) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return {reinterpret_cast<utl::byte const*>(&settings), sizeof(SettingsType)};
}

// The same, to read the stored bytes into.
utl::span<utl::byte> AsBlob(SettingsType& settings) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return {reinterpret_cast<utl::byte*>(&settings), sizeof(SettingsType)};
}

/*
 * Sum of every byte but the checksum's own. It is there to catch a truncated or foreign
 * blob, not to detect tampering, and a sum does that for one byte of overhead.
 *
 * Every other byte is walked, rather than stopping at the checksum's offset: whether the
 * struct ends in padding depends on how many animations there are, and a byte the sum did
 * not cover would be a byte a damaged blob could hide in. Zero-initialising every instance
 * is what makes the padding a defined value to sum over.
 */
uint8_t CalcChecksum(SettingsType const& settings) {
  utl::span<utl::byte const> const bytes{AsBlob(settings)};
  uint8_t checksum{0u};

  for (size_t index{0u}; index < bytes.size(); index++) {
    if (index == offsetof(SettingsType, checksum)) {
      continue;
    }

    checksum = static_cast<uint8_t>(checksum + utl::to_integer<uint8_t>(bytes[index]));
  }
  return checksum;
}

bool IsValid(SettingsType const& settings) {
  if (settings.magic != kSettingsMagic) {
    return false;
  }
  if (settings.version != kSettingsVersion) {
    return false;
  }

  return settings.checksum == CalcChecksum(settings);
}

/*
 * One block per overlay rather than a loop: Overlays names its three flat, and the private
 * members a loop would need are not reachable from here. The blocks are guarded the same
 * way the accessors are, so a slot whose overlay is switched off stays at the zero the
 * struct was initialised with and reads back as a switched-off overlay.
 */
void GatherOverlays(SettingsType& settings) {
  Overlays const& overlays{Overlays::GetInstance()};

#if OVERLAYS_SUPPORT_DATE
  OverlaySettingsType& date{settings.overlays[kOverlaySlotDate]};
  date.period_in_minutes = overlays.GetDatePeriodInMinutes();
  date.endurance_in_seconds = overlays.GetDateEnduranceInSeconds();
  date.month = overlays.GetDateMonth();
  date.day = overlays.GetDateDay();
  date.valid_in_days = overlays.GetDateValidInDays();
  date.speed = overlays.GetDateSpeed();
  date.font = static_cast<uint8_t>(overlays.GetDateFont());
  date.is_active = overlays.GetDateIsActive() ? 1u : 0u;
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
  OverlaySettingsType& temperature{settings.overlays[kOverlaySlotTemperature]};
  temperature.period_in_minutes = overlays.GetTemperaturePeriodInMinutes();
  temperature.endurance_in_seconds = overlays.GetTemperatureEnduranceInSeconds();
  temperature.month = overlays.GetTemperatureMonth();
  temperature.day = overlays.GetTemperatureDay();
  temperature.valid_in_days = overlays.GetTemperatureValidInDays();
  temperature.speed = overlays.GetTemperatureSpeed();
  temperature.font = static_cast<uint8_t>(overlays.GetTemperatureFont());
  temperature.is_active = overlays.GetTemperatureIsActive() ? 1u : 0u;
#endif
#if OVERLAYS_SUPPORT_TEXT
  OverlaySettingsType& text{settings.overlays[kOverlaySlotText]};
  text.period_in_minutes = overlays.GetTextPeriodInMinutes();
  text.endurance_in_seconds = overlays.GetTextEnduranceInSeconds();
  text.month = overlays.GetTextMonth();
  text.day = overlays.GetTextDay();
  text.valid_in_days = overlays.GetTextValidInDays();
  text.speed = overlays.GetTextSpeed();
  text.font = static_cast<uint8_t>(overlays.GetTextFont());
  text.is_active = overlays.GetTextIsActive() ? 1u : 0u;

  string_tools::StringCopy(settings.overlay_text, overlays.GetTextText());
#endif
}

/*
 * The setters that validate what they are given are left to refuse a value the store should
 * never have held - the setting then stays at its default, which is the same answer a blob
 * from another build gets.
 */
void ApplyOverlays(SettingsType const& settings) {
  Overlays& overlays{Overlays::GetInstance()};

#if OVERLAYS_SUPPORT_DATE
  OverlaySettingsType const& date{settings.overlays[kOverlaySlotDate]};
  overlays.SetDateMonth(date.month);
  overlays.SetDateDay(date.day);
  overlays.SetDateValidInDays(date.valid_in_days);
  overlays.SetDateSpeed(date.speed);
  static_cast<void>(overlays.SetDatePeriodInMinutes(date.period_in_minutes));
  static_cast<void>(overlays.SetDateEnduranceInSeconds(date.endurance_in_seconds));
  static_cast<void>(overlays.SetDateFont(static_cast<Text::FontType>(date.font)));
  overlays.SetDateIsActive(date.is_active != 0u);
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
  OverlaySettingsType const& temperature{settings.overlays[kOverlaySlotTemperature]};
  overlays.SetTemperatureMonth(temperature.month);
  overlays.SetTemperatureDay(temperature.day);
  overlays.SetTemperatureValidInDays(temperature.valid_in_days);
  overlays.SetTemperatureSpeed(temperature.speed);
  static_cast<void>(overlays.SetTemperaturePeriodInMinutes(temperature.period_in_minutes));
  static_cast<void>(overlays.SetTemperatureEnduranceInSeconds(temperature.endurance_in_seconds));
  static_cast<void>(overlays.SetTemperatureFont(static_cast<Text::FontType>(temperature.font)));
  overlays.SetTemperatureIsActive(temperature.is_active != 0u);
#endif
#if OVERLAYS_SUPPORT_TEXT
  OverlaySettingsType const& text{settings.overlays[kOverlaySlotText]};
  overlays.SetTextMonth(text.month);
  overlays.SetTextDay(text.day);
  overlays.SetTextValidInDays(text.valid_in_days);
  overlays.SetTextSpeed(text.speed);
  static_cast<void>(overlays.SetTextPeriodInMinutes(text.period_in_minutes));
  static_cast<void>(overlays.SetTextEnduranceInSeconds(text.endurance_in_seconds));
  static_cast<void>(overlays.SetTextFont(static_cast<Text::FontType>(text.font)));

  // The text before the switch, so an overlay that comes back active comes back with
  // what it is meant to show rather than with the previous run's text for one period.
  overlays.SetTextText(settings.overlay_text.data(), OVERLAY_TEXT_TEXT_SIZE);
  overlays.SetTextIsActive(text.is_active != 0u);
#endif
}

#if OVERLAYS_SUPPORT_SHOWPIECE
void GatherShowpiece(SettingsType& settings) {
  Overlays const& overlays{Overlays::GetInstance()};
  ShowpieceSettingsType& showpiece{settings.overlay_showpiece};
  showpiece.endurance_in_seconds = overlays.GetShowpieceEnduranceInSeconds();
  showpiece.month = overlays.GetShowpieceMonth();
  showpiece.day = overlays.GetShowpieceDay();
  showpiece.valid_in_days = overlays.GetShowpieceValidInDays();
  showpiece.hour = overlays.GetShowpieceHour();
  showpiece.minute = overlays.GetShowpieceMinute();
  showpiece.speed = overlays.GetShowpieceSpeed();
  showpiece.piece = utl::to_underlying(overlays.GetShowpiecePiece());
  showpiece.is_active = overlays.GetShowpieceIsActive() ? 1u : 0u;
}
#endif

#if OVERLAYS_SUPPORT_SHOWPIECE
void ApplyShowpiece(SettingsType const& settings) {
  Overlays& overlays{Overlays::GetInstance()};
  ShowpieceSettingsType const& showpiece{settings.overlay_showpiece};
  overlays.SetShowpieceMonth(showpiece.month);
  overlays.SetShowpieceDay(showpiece.day);
  overlays.SetShowpieceValidInDays(showpiece.valid_in_days);
  overlays.SetShowpieceSpeed(showpiece.speed);
  static_cast<void>(overlays.SetShowpiecePiece(static_cast<Showpiece::PieceType>(showpiece.piece)));
  static_cast<void>(overlays.SetShowpieceHour(showpiece.hour));
  static_cast<void>(overlays.SetShowpieceMinute(showpiece.minute));
  static_cast<void>(overlays.SetShowpieceEnduranceInSeconds(showpiece.endurance_in_seconds));
  overlays.SetShowpieceIsActive(showpiece.is_active != 0u);
}
#endif

void GatherDisplay(SettingsType& settings) {
  Display const& display{Display::GetInstance()};
  settings.colour_red = display.GetColorRed();
  settings.colour_green = display.GetColorGreen();
  settings.colour_blue = display.GetColorBlue();
  settings.brightness = display.GetBrightness();
  settings.brightness_use_automatic = display.GetBrightnessUseAutomatic() ? 1u : 0u;
  settings.brightness_use_gamma_correction = display.GetBrightnessUseGammaCorrection() ? 1u : 0u;
}

void GatherAnimations(SettingsType& settings) {
  Animations const& animations{Animations::GetInstance()};
  settings.animations_mode = static_cast<uint8_t>(animations.GetMode());
  // The selected animation, not the running one: a selecting mode changes what runs on
  // every word change, and storing that would mean a write every few minutes.
  settings.animation_id = static_cast<uint8_t>(animations.GetAnimation());

  for (uint_fast8_t index{0u}; index < Animations::kNumberOfAnimations; index++) {
    auto const animation_id{static_cast<Animations::AnimationIdType>(index)};

    settings.animation_task_cycles[index] = animations.GetTaskCycle(animation_id);
    settings.animation_favourites[index] = animations.IsFavourite(animation_id);
  }
}

void GatherNightSwitch(SettingsType& settings) {
  NightSwitch const& night_switch{NightSwitch::GetInstance()};
  settings.night_switch_is_active = night_switch.GetIsActive() ? 1u : 0u;
  settings.night_switch_start_hour = night_switch.GetStartHour();
  settings.night_switch_start_minute = night_switch.GetStartMinute();
  settings.night_switch_end_hour = night_switch.GetEndHour();
  settings.night_switch_end_minute = night_switch.GetEndMinute();
  settings.night_switch_brightness = night_switch.GetNightBrightness();
}

// Read from the modules that own the settings, never from a copy kept here - a second
// copy is what would need keeping in step.
SettingsType Gather() {
  SettingsType settings{};

  settings.magic = kSettingsMagic;
  settings.version = kSettingsVersion;

  GatherDisplay(settings);

  settings.clock_mode = static_cast<uint8_t>(Clock::GetInstance().GetMode());
  settings.clock_show_it_is_permanently = Clock::GetInstance().GetShowItIsPermanently() ? 1u : 0u;

  GatherAnimations(settings);

  Illuminance const& illuminance{Illuminance::GetInstance()};
  settings.illuminance_calibration_max = illuminance.GetCalibrationValuesMaxValue();
  settings.illuminance_calibration_min = illuminance.GetCalibrationValuesMinValue();

  GatherNightSwitch(settings);

  ColorCycle const& color_cycle{ColorCycle::GetInstance()};
  settings.color_cycle_is_active = color_cycle.GetIsActive() ? 1u : 0u;
  settings.color_cycle_task_cycle = color_cycle.GetTaskCycle();

  GatherOverlays(settings);
#if OVERLAYS_SUPPORT_SHOWPIECE
  GatherShowpiece(settings);
#endif

  settings.checksum = CalcChecksum(settings);
  return settings;
}

void ApplyDisplay(SettingsType const& settings) {
  Display& display{Display::GetInstance()};
  display.SetColor(settings.colour_red, settings.colour_green, settings.colour_blue);
  display.SetBrightnessUseAutomatic(settings.brightness_use_automatic != 0u);
  display.SetBrightnessUseGammaCorrection(settings.brightness_use_gamma_correction != 0u);
  // After the two switches, because it is this call that recalculates what reaches the
  // LEDs, and it has to do so with both of them already in place.
  display.SetBrightness(settings.brightness);
}

void ApplyAnimations(SettingsType const& settings) {
  Animations& animations{Animations::GetInstance()};

  for (uint_fast8_t index{0u}; index < Animations::kNumberOfAnimations; index++) {
    auto const animation_id{static_cast<Animations::AnimationIdType>(index)};

    animations.SetFavourite(animation_id, settings.animation_favourites[index]);
    animations.SetTaskCycle(animation_id, settings.animation_task_cycles[index]);
  }

  // The animation before the mode: setting the mode to ModeType::kFixed makes the selected
  // animation the current one, so it has to find the restored one rather than the default.
  animations.SetAnimation(static_cast<Animations::AnimationIdType>(settings.animation_id));
  animations.SetMode(static_cast<Animations::ModeType>(settings.animations_mode));
}

void ApplyNightSwitch(SettingsType const& settings) {
  NightSwitch& night_switch{NightSwitch::GetInstance()};
  night_switch.SetStartHour(settings.night_switch_start_hour);
  night_switch.SetStartMinute(settings.night_switch_start_minute);
  night_switch.SetEndHour(settings.night_switch_end_hour);
  night_switch.SetEndMinute(settings.night_switch_end_minute);
  night_switch.SetNightBrightness(settings.night_switch_brightness);
  // Last of the five, because switching it on is what makes the next tick an edge - and
  // an edge acting on a half-restored window would use yesterday's times.
  night_switch.SetIsActive(settings.night_switch_is_active != 0u);
}

void Apply(SettingsType const& settings) {
  ApplyDisplay(settings);

  Clock::GetInstance().SetMode(static_cast<Clock::ModeType>(settings.clock_mode));
  Clock::GetInstance().SetShowItIsPermanently(settings.clock_show_it_is_permanently != 0u);

  ApplyAnimations(settings);

  Illuminance& illuminance{Illuminance::GetInstance()};
  illuminance.SetCalibrationValuesMaxValue(settings.illuminance_calibration_max);
  illuminance.SetCalibrationValuesMinValue(settings.illuminance_calibration_min);

  ApplyNightSwitch(settings);

  ColorCycle& color_cycle{ColorCycle::GetInstance()};
  color_cycle.SetTaskCycle(settings.color_cycle_task_cycle);
  /*
   * After the speed, for the night switch's reason read across: switching it on puts a
   * colour on the strip there and then, and doing that before the speed has landed would
   * start the wheel at whatever rate the defaults left behind.
   */
  color_cycle.SetIsActive(settings.color_cycle_is_active != 0u);

  ApplyOverlays(settings);
#if OVERLAYS_SUPPORT_SHOWPIECE
  ApplyShowpiece(settings);
#endif
}

}  // namespace

utl::Status Load() {
  SettingsType settings{};
  utl::Status return_value{Storage::GetInstance().Read(AsBlob(settings))};

  if (return_value.IsOk() && !IsValid(settings)) {
    return_value = PersistenceError::kInvalidFormat;
  }
  if (return_value.IsOk()) {
    Apply(settings);
  } else {
    // The reason Load() answers is the read's; a store that cannot be cleared either adds nothing.
    static_cast<void>(Storage::GetInstance().Clear());
  }

  last_saved = Gather();
  return return_value;
}

void Task() {
  SettingsType const current{Gather()};

  /*
   * The padding is what makes this defined, and both sides are zero-initialised for
   * exactly that reason - see the struct's own comment. Comparing member by member is
   * what bugprone-suspicious-memory-comparison asks for whenever the struct ends in
   * padding, and is the copy that would fall behind the next setting somebody adds;
   * cert-exp42-c and cert-flp37-c are that check under the names of CERT's rules, and each
   * reports it on its own.
   */
  // memcmp(), which MISRA bans, for the same reason: it is the bytes that are compared, as
  // Write() stores them.
  // NOLINTNEXTLINE(bugprone-unsafe-functions,bugprone-suspicious-memory-comparison,cert-exp42-c,cert-flp37-c)
  if (memcmp(&current, &last_saved, sizeof(current)) == 0) {
    return;
  }

  if (Storage::GetInstance().Write(AsBlob(current)).IsOk()) {
    last_saved = current;
  }
}

utl::Status Save() {
  SettingsType const current{Gather()};
  utl::Status const status{Storage::GetInstance().Write(AsBlob(current))};

  if (status.IsOk()) {
    last_saved = current;
  }
  return status;
}

utl::Status Reset() {
  Display::GetInstance().ResetToDefaults();
  Clock::GetInstance().ResetToDefaults();
  Animations::GetInstance().ResetToDefaults();
  Illuminance::GetInstance().ResetToDefaults();
  Overlays::GetInstance().ResetToDefaults();
  NightSwitch::GetInstance().ResetToDefaults();
  ColorCycle::GetInstance().ResetToDefaults();

  utl::Status const return_value{Storage::GetInstance().Clear()};

  last_saved = Gather();
  return return_value;
}

}  // namespace persistence
