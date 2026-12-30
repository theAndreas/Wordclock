// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the serial commands are called and which options they take.
 *
 * See the header on why this table is here and what it mirrors.
 */

#include "Communication/message_catalog.h"

#include <stdint.h>

#include "utl/all_any_of.h"
#include "utl/array.h"
#include "utl/limits.h"
#include "utl/utility.h"
// The command numbers are taken from here rather than copied, so they cannot fall behind
// the firmware. Its OVERLAYS_SUPPORT_* switches reach the entries below through it too.
#include "MsgCmdParser.h"
// For RpcIdType alone, which the procedure names below are counted against - they are the
// one list here that is written beside the firmware rather than derived from it.
#include "MsgCmdRemoteProcedureCallParser.h"
/*
 * For the ANIMATIONS_SUPPORT_* switches, under which the animations' names stand as their ids
 * do, and for the counts the name lists are held to, Animations::kNumberOfAnimations and
 * Text::kNumberOfFonts. The fonts' names stand under no switch, as FontType keeps every font,
 * built in or not.
 */
#include "Animations.h"
#include "Showpiece.h"
#include "Text.h"
/*
 * For the ranges. The limits themselves are private to these classes, but the predicates
 * that test them are public and constexpr, so the range can be measured rather than
 * copied.
 */
#include "ClockDate.h"
#include "ClockTime.h"
#include "Display.h"

namespace message_catalog {

// Everything up to the functions of the interface is local to this file, so Doxygen leaves it out.
/*! \cond */

// The bounds of an option, measured off the firmware's own predicate instead of copied
// from beside it. A macro, as it gives two initializers of the option, which no function can.
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define MEASURED(ValueType, IsValid) \
  FindMinimum<ValueType>(IsValid), FindMaximum<ValueType>(IsValid)

namespace {

// For the options the firmware bounds only by the width of the argument: the overlay
// periods and endurances reject nothing but zero, and the speeds nothing at all.
constexpr uint16_t kByteMax{255u};

// Counted rather than written out, so a value list and its length cannot drift apart.
template <typename T, size_t N>
constexpr uint8_t NumberOf(utl::array<T, N> const& /*table*/) {
  return static_cast<uint8_t>(N);
}

/*
 * Walk the whole range of the value's own type and ask the firmware which values it
 * accepts. Searching beats copying the limits: they are private, and a copy is a number
 * that can quietly fall behind. The type parameter keeps the search inside what the
 * predicate takes, so a byte predicate is never asked about 300.
 */
template <typename ValueType, typename PredicateType>
constexpr uint16_t FindMinimum(PredicateType is_valid) {
  constexpr uint32_t kLimit{utl::numeric_limits<ValueType>::Max()};

  for (uint32_t value{0u}; value <= kLimit; value++) {
    if (is_valid(static_cast<ValueType>(value))) {
      return static_cast<uint16_t>(value);
    }
  }

  return 0u;
}

template <typename ValueType, typename PredicateType>
constexpr uint16_t FindMaximum(PredicateType is_valid) {
  constexpr uint32_t kLimit{utl::numeric_limits<ValueType>::Max()};

  for (uint32_t value{kLimit + 1u}; value > 0u; value--) {
    if (is_valid(static_cast<ValueType>(value - 1u))) {
      return static_cast<uint16_t>(value - 1u);
    }
  }

  return 0u;
}

// The names of every option that carries a flag rather than a number.
constexpr auto kBooleanValueNames{utl::make_array("off", "on")};

/*
 * MsgCmdRemoteProcedureCallParser::RpcIdType, from RpcIdType::kNone + 1 onwards. NONE is the
 * initial value of the parser's rpc_id_ member, not a procedure: asking for it lands in the
 * default case and answers ErrorType::kRpcIdUnknown. Offering it would offer a guaranteed
 * error, the same reason CommandType::kNone is left out of the command list.
 */
constexpr auto kRemoteProcedureValueNames{utl::make_array(
    "Illuminance calibration maximum", "Illuminance calibration minimum", "Display enable",
    "Display disable", "Display show", "Display clear", "Display test", "Colour red increment",
    "Colour green increment", "Colour blue increment", "Colour red decrement",
    "Colour green decrement", "Colour blue decrement", "Brightness increment",
    "Brightness decrement", "Brightness automatic on", "Brightness automatic off",
    "Gamma correction on", "Gamma correction off", "Power on", "Power off", "Clock refresh",
    "Animation start", "Animation abort", "Overlay date show", "Overlay temperature show",
    "Overlay text show", "Overlay abort", "Settings save", "Settings reset", "System restart",
    "Time resynchronise", "Network reconnect", "Animation next", "Animation previous",
    "Clock mode next", "Display toggle", "Brightness automatic toggle", "Gamma correction toggle",
    "Colour reset", "Overlay showpiece show")};

/*
 * The command numbers and the value lists of the enumerations come out of the firmware
 * itself; this list does not, so it is the one that can fall behind. A procedure added to
 * RpcIdType without a name here would be offered as the name of the procedure before it.
 * RpcIdType::kNone has no name, hence the one.
 */
static_assert(
    NumberOf(kRemoteProcedureValueNames) ==
        (MsgCmdRemoteProcedureCallParser::kNumberOfProcedures - 1u),
    "the remote procedure names have fallen behind MsgCmdRemoteProcedureCallParser::RpcIdType");

// The names of Clock::ModeType.
constexpr auto kClockModeValueNames{utl::make_array("Wessi", "Ossi", "Rhein-Ruhr", "Schwaben")};

// Animations::AnimationIdType, under the same switches as the enum. Its values shift as
// soon as one animation is switched off, so a fixed list would name the wrong ones.
constexpr utl::array<char const*, Animations::kNumberOfAnimations> kAnimationValueNames{
    {"None",
#if ANIMATIONS_SUPPORT_CURSOR
     "Cursor",
#endif
#if ANIMATIONS_SUPPORT_TELETYPE
     "Teletype",
#endif
#if ANIMATIONS_SUPPORT_DROP
     "Drop",
#endif
#if ANIMATIONS_SUPPORT_SHIFT
     "Shift",
#endif
#if ANIMATIONS_SUPPORT_FADE
     "Fade",
#endif
#if ANIMATIONS_SUPPORT_SNAKE
     "Snake",
#endif
#if ANIMATIONS_SUPPORT_WIPE
     "Wipe",
#endif
#if ANIMATIONS_SUPPORT_CUBE
     "Cube",
#endif
#if ANIMATIONS_SUPPORT_FLICKER
     "Flicker",
#endif
#if ANIMATIONS_SUPPORT_SQUEEZE
     "Squeeze",
#endif
#if ANIMATIONS_SUPPORT_EXPLODE_PIXELS
     "Explode pixels",
#endif
#if ANIMATIONS_SUPPORT_EXPLODE_WORDS
     "Explode words",
#endif
#if ANIMATIONS_SUPPORT_MATRIX
     "Matrix",
#endif
#if ANIMATIONS_SUPPORT_ROLL
     "Roll",
#endif
#if ANIMATIONS_SUPPORT_COLLAPSE
     "Collapse",
#endif
#if ANIMATIONS_SUPPORT_MORPH
     "Morph",
#endif
#if ANIMATIONS_SUPPORT_CROSSFADE
     "Crossfade",
#endif
#if ANIMATIONS_SUPPORT_DISSOLVE
     "Dissolve",
#endif
#if ANIMATIONS_SUPPORT_RIPPLE
     "Ripple",
#endif
#if ANIMATIONS_SUPPORT_SPIRAL
     "Spiral",
#endif
#if ANIMATIONS_SUPPORT_REELS
     "Reels",
#endif
#if ANIMATIONS_SUPPORT_READING
     "Reading",
#endif
#if ANIMATIONS_SUPPORT_RADAR
     "Radar",
#endif
#if ANIMATIONS_SUPPORT_CURTAIN
     "Curtain",
#endif
#if ANIMATIONS_SUPPORT_BLINDS
     "Blinds",
#endif
#if ANIMATIONS_SUPPORT_SAND
     "Sand",
#endif
#if ANIMATIONS_SUPPORT_LIFE
     "Life",
#endif
#if ANIMATIONS_SUPPORT_DECODE
     "Decode",
#endif
#if ANIMATIONS_SUPPORT_SWARM
     "Swarm"
#endif
    }};
// Sized by the enumeration, under whose switches the names stand: a name too many does not
// compile, and one too few leaves the last entry empty, which this catches.
static_assert(kAnimationValueNames[Animations::kNumberOfAnimations - 1u] != nullptr,
              "an animation has no name");

// The names of Animations::ModeType.
constexpr auto kAnimationModeValueNames{utl::make_array("Fixed", "Random", "Sequence")};

// The names of Text::FontType, every one of them: the enumeration keeps a font the build leaves
// out, which then draws nothing (see Text), so a name left out would shift those behind it.
constexpr auto kFontValueNames{utl::make_array("5x8", "7x9", "7x10", "9x10", "10x10")};
static_assert(NumberOf(kFontValueNames) == Text::kNumberOfFonts,
              "a font without a name, or a name without a font");

// Where the values are named, the names are the range: the first one sits at the minimum
// and there are as many values as names.
// Three initializers of the option, as MEASURED gives two.
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define NAMED(Minimum, Names) \
  (Minimum), static_cast<uint16_t>((Minimum) + NumberOf(Names) - 1u), (Names)

// The options of MsgCmdRemoteProcedureCallParser. Starts at one, RpcIdType::kNone being left out.
constexpr auto kRemoteProcedureCallOptions{utl::make_array(
    OptionType{'P', "Procedure", ArgumentType::kUint8, NAMED(1u, kRemoteProcedureValueNames)})};

// The options of MsgCmdDisplayColorParser.
constexpr auto kDisplayColorOptions{
    utl::make_array(OptionType{'R', "Red", ArgumentType::kUint8, 0u, kByteMax},
                    OptionType{'G', "Green", ArgumentType::kUint8, 0u, kByteMax},
                    OptionType{'B', "Blue", ArgumentType::kUint8, 0u, kByteMax})};

// The options of MsgCmdDisplayBrightnessParser.
constexpr auto kDisplayBrightnessOptions{utl::make_array(
    OptionType{'B', "Brightness", ArgumentType::kUint8, 0u, kByteMax},
    OptionType{'A', "Automatic", ArgumentType::kUint8, NAMED(0u, kBooleanValueNames)},
    OptionType{'G', "Gamma correction", ArgumentType::kUint8, NAMED(0u, kBooleanValueNames)})};

// MsgCmdDisplayPixelParser. The index is a uint16 as soon as the display has more than
// 255 pixels; 110 here, so the parser compiles it as a uint8.
constexpr auto kDisplayPixelOptions{utl::make_array(
    OptionType{'I', "Index", ArgumentType::kUint8, 0u, DISPLAY_NUMBER_OF_PIXELS - 1u},
    OptionType{'S', "State", ArgumentType::kUint8, NAMED(0u, kBooleanValueNames)})};

/*
 * MsgCmdBaseOverlayParser, shared by the date, temperature and text commands. Only the
 * text overlay reads the text: the other two answer the parser's SetText() and
 * SendAnswerText() with empty bodies, so a text sent to them is accepted, discarded and
 * never answered. It is therefore the last entry rather than one in the middle, which
 * lets those two share this table and simply stop one option short of it.
 */
constexpr auto kOverlayOptions{
    utl::make_array(OptionType{'P', "Period (minutes)", ArgumentType::kUint8, 1u, kByteMax},
                    OptionType{'E', "Endurance (s)", ArgumentType::kUint8, 1u, kByteMax},
                    OptionType{'M', "Month", ArgumentType::kUint8, 0u, 12u},
                    OptionType{'D', "Day", ArgumentType::kUint8, 0u, 31u},
                    OptionType{'V', "Valid in days", ArgumentType::kUint8, 0u, kByteMax},
                    OptionType{'A', "Active", ArgumentType::kUint8, NAMED(0u, kBooleanValueNames)},
                    OptionType{'S', "Speed", ArgumentType::kUint8, 0u, kByteMax},
                    OptionType{'F', "Font", ArgumentType::kUint8, NAMED(0u, kFontValueNames)},
                    OptionType{'T', "Text", ArgumentType::kString, 0u, 0u})};

// The overlays that have no text of their own stop one short of the shared table. Derived
// from its length rather than written out, so it follows if an option is added.
constexpr uint8_t kNumberOfOverlayOptionsWithoutText{
    static_cast<uint8_t>(NumberOf(kOverlayOptions) - 1u)};

/*
 * Stopping one short only leaves out the text as long as the text is what sits last.
 * Appending an option would otherwise hide that one and offer the text instead, to two
 * overlays that do not read it - quietly, since both lists would still be the right
 * length.
 */
static_assert(
    kOverlayOptions[kNumberOfOverlayOptionsWithoutText].short_name == 'T',
    "the text has to be the last of the overlay options, see NumberOfOverlayOptionsWithoutText");

#if OVERLAYS_SUPPORT_SHOWPIECE
// Showpiece::PieceType, in the order of the enum.
constexpr auto kPieceValueNames{utl::make_array("Fireworks", "Rainbow", "Heartbeat")};
static_assert(NumberOf(kPieceValueNames) == Showpiece::kNumberOfPieces,
              "a piece without a name, or a name without a piece");

// MsgCmdOverlayShowpieceParser, a time of the day in place of the period of the others.
constexpr auto kOverlayShowpieceOptions{
    utl::make_array(OptionType{'A', "Active", ArgumentType::kUint8, NAMED(0u, kBooleanValueNames)},
                    OptionType{'M', "Month", ArgumentType::kUint8, 0u, 12u},
                    OptionType{'D', "Day", ArgumentType::kUint8, 0u, 31u},
                    OptionType{'V', "Valid in days", ArgumentType::kUint8, 0u, kByteMax},
                    OptionType{'H', "Hour", ArgumentType::kUint8,
                               MEASURED(ClockTime::HourType, ClockTime::IsHourValid)},
                    OptionType{'N', "Minute", ArgumentType::kUint8,
                               MEASURED(ClockTime::MinuteType, ClockTime::IsMinuteValid)},
                    OptionType{'E', "Endurance (s)", ArgumentType::kUint8, 1u, kByteMax},
                    OptionType{'S', "Speed", ArgumentType::kUint8, 0u, kByteMax},
                    OptionType{'K', "Kind", ArgumentType::kUint8, NAMED(0u, kPieceValueNames)})};
#endif

/*
 * MsgCmdStatusParser. Every one of them read-only: the command takes no options at all,
 * and these names exist so that its answer can be read back through them. The bounds are
 * therefore left at zero - nothing offers these to be typed, so nothing has a range to
 * check against.
 */
#define READ_ONLY 0u, 0u, {}, true

constexpr auto kStatusOptions{
    utl::make_array(OptionType{'V', "Firmware version", ArgumentType::kString, READ_ONLY},
                    /*
                     * Three fields rather than one count. A single number has to be in some unit,
                     * and every unit that fits a uint16 runs out on a clock that is meant to hang
                     * on a wall for years - minutes did, after 45 days. Days carry the range, hours
                     * and minutes the resolution, and none of them has to be divided by a reader.
                     */
                    OptionType{'U', "Uptime (days)", ArgumentType::kUint16, READ_ONLY},
                    OptionType{'H', "Uptime (hours)", ArgumentType::kUint8, READ_ONLY},
                    OptionType{'N', "Uptime (minutes)", ArgumentType::kUint8, READ_ONLY},
                    OptionType{'I', "Illuminance (lx)", ArgumentType::kUint16, READ_ONLY},
                    OptionType{'T', "Temperature", ArgumentType::kString, READ_ONLY},
                    OptionType{'A', "Address", ArgumentType::kString, READ_ONLY},
                    OptionType{'Q', "Link quality (dBm)", ArgumentType::kString, READ_ONLY},
                    OptionType{'M', "Free memory (KiB)", ArgumentType::kUint16, READ_ONLY})};

// MsgCmdNightSwitchParser. Brightness zero is the display switched off rather than a
// dimming of nothing, which is what lets one field carry both wishes.
constexpr auto kNightSwitchOptions{
    utl::make_array(OptionType{'A', "Active", ArgumentType::kUint8, NAMED(0u, kBooleanValueNames)},
                    OptionType{'H', "Start hour", ArgumentType::kUint8, 0u, 23u},
                    OptionType{'M', "Start minute", ArgumentType::kUint8, 0u, 59u},
                    OptionType{'E', "End hour", ArgumentType::kUint8, 0u, 23u},
                    OptionType{'N', "End minute", ArgumentType::kUint8, 0u, 59u},
                    OptionType{'B', "Night brightness", ArgumentType::kUint8, 0u, kByteMax})};

/*
 * MsgCmdColorCycleParser. The hue is read-only: it is where the wheel has got to, which is
 * worth seeing and not worth setting - command 2 is how a colour is chosen. Speed is the same
 * kind of number as the animation speed above, scheduler ticks per step, and zero there is a
 * cycle standing still rather than a value to refuse.
 */
constexpr auto kColorCycleOptions{
    utl::make_array(OptionType{'A', "Active", ArgumentType::kUint8, NAMED(0u, kBooleanValueNames)},
                    OptionType{'S', "Speed", ArgumentType::kUint8, 0u, kByteMax},
                    OptionType{'H', "Hue", ArgumentType::kUint8, READ_ONLY})};

/*
 * MsgCmdConsoleParser. The password is an input and never an answer, the same as the pass
 * phrase below; what is read back is whether one is set. Sending the command with no password
 * at all clears it, which is the way back for a clock nobody can log into any more.
 */
constexpr auto kConsoleOptions{
    utl::make_array(OptionType{'P', "Console password", ArgumentType::kString, 0u, 0u},
                    OptionType{'A', "Protected", ArgumentType::kUint8, READ_ONLY})};

// MsgCmdNetworkParser. The pass phrase is an input and never an answer, so it carries no
// range and is never read back - see the parser for why.
constexpr auto kNetworkOptions{
    utl::make_array(OptionType{'S', "Network name", ArgumentType::kString, 0u, 0u},
                    OptionType{'P', "Pass phrase", ArgumentType::kString, 0u, 0u})};

// The options of MsgCmdClockModeParser.
constexpr auto kClockModeOptions{utl::make_array(
    OptionType{'M', "Mode", ArgumentType::kUint8, NAMED(0u, kClockModeValueNames)},
    OptionType{'I', "It is permanently", ArgumentType::kUint8, NAMED(0u, kBooleanValueNames)})};

// The options of MsgCmdAnimationParser.
constexpr auto kAnimationOptions{utl::make_array(
    OptionType{'A', "Animation", ArgumentType::kUint8, NAMED(0u, kAnimationValueNames)},
    OptionType{'M', "Mode", ArgumentType::kUint8, NAMED(0u, kAnimationModeValueNames)},
    OptionType{'S', "Speed", ArgumentType::kUint8, 0u, kByteMax},
    OptionType{'F', "Favourite", ArgumentType::kUint8, 0u, kByteMax})};

// The options of MsgCmdTimeParser.
constexpr auto kTimeOptions{
    utl::make_array(OptionType{'H', "Hour", ArgumentType::kUint8,
                               MEASURED(ClockTime::HourType, ClockTime::IsHourValid)},
                    OptionType{'M', "Minute", ArgumentType::kUint8,
                               MEASURED(ClockTime::MinuteType, ClockTime::IsMinuteValid)},
                    OptionType{'S', "Second", ArgumentType::kUint8,
                               MEASURED(ClockTime::SecondType, ClockTime::IsSecondValid)})};

// The options of MsgCmdDateParser.
constexpr auto kDateOptions{
    utl::make_array(OptionType{'Y', "Year", ArgumentType::kUint16,
                               MEASURED(ClockDate::YearType, ClockDate::IsYearValid)},
                    OptionType{'M', "Month", ArgumentType::kUint8,
                               MEASURED(ClockDate::MonthType, ClockDate::IsMonthValid)},
                    OptionType{'D', "Day", ArgumentType::kUint8,
                               MEASURED(ClockDate::DayType, ClockDate::IsDayValid)})};

/*
 * The numbers come from the enumeration itself, so they follow it instead of having to be
 * kept level with it - including when a support switch shortens it, which is why the
 * overlay entries carry the same guards the enumerators do. CommandType::kNone is left out, it
 * is not a command that can be sent. Sending a command with no option at all asks the
 * firmware for its current settings, which is why every entry is useful on its own.
 */
constexpr auto kCommands{utl::make_array(
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kRemoteProcedureCall),
                "Remote procedure call", kRemoteProcedureCallOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kDisplayColor), "Display colour",
                kDisplayColorOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kDisplayBrightness),
                "Display brightness", kDisplayBrightnessOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kDisplayPixel), "Display pixel",
                kDisplayPixelOptions},
#if OVERLAYS_SUPPORT_DATE
    CommandType{
        utl::to_underlying(MsgCmdParser::CommandType::kOverlayDate), "Overlay date",
        utl::span<OptionType const>{kOverlayOptions.data(), kNumberOfOverlayOptionsWithoutText}},
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
    CommandType{
        utl::to_underlying(MsgCmdParser::CommandType::kOverlayTemperature), "Overlay temperature",
        utl::span<OptionType const>{kOverlayOptions.data(), kNumberOfOverlayOptionsWithoutText}},
#endif
#if OVERLAYS_SUPPORT_TEXT
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kOverlayText), "Overlay text",
                kOverlayOptions},
#endif
#if OVERLAYS_SUPPORT_SHOWPIECE
    // Beside the other overlays, though its number is the last.
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kOverlayShowpiece),
                "Overlay showpiece", kOverlayShowpieceOptions},
#endif
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kClockMode), "Clock mode",
                kClockModeOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kAnimation), "Animation",
                kAnimationOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kTime), "Time", kTimeOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kDate), "Date", kDateOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kStatus), "Status", kStatusOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kNetwork), "Network",
                kNetworkOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kNightSwitch), "Night switch",
                kNightSwitchOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kColorCycle), "Colour cycle",
                kColorCycleOptions},
    CommandType{utl::to_underlying(MsgCmdParser::CommandType::kConsole), "Console access",
                kConsoleOptions})};

constexpr uint8_t kNumberOfCommands{NumberOf(kCommands)};

/*
 * The message builder builds this many option rows once and shows the ones a command
 * needs, so a command with more options than that would have some of them unreachable.
 * Checked here rather than trusted, because the two live in different files.
 */
constexpr bool AreOptionCountsWithinBounds() {
  return utl::all_of(kCommands.begin(), kCommands.end(), [](CommandType const& command) {
    return command.options.size() <= kMaxNumberOfOptions;
  });
}

static_assert(AreOptionCountsWithinBounds(),
              "a command has more options than kMaxNumberOfOptions allows rows for");

/*
 * Naming the values makes the names the range: the dropdown offers one entry per name and
 * the builder sends Minimum plus the position picked, so a range wider than the list would
 * promise values that cannot be picked, and a narrower one would name values outside it.
 * NAMED() gets this right by construction; this keeps a range written out by hand from
 * getting it wrong.
 */
constexpr bool AreNamedRangesConsistent() {
  for (CommandType const& command : kCommands) {
    for (OptionType const& option : command.options) {
      if (option.value_names.empty()) {
        continue;
      }
      if ((option.maximum - option.minimum + 1u) != option.value_names.size()) {
        return false;
      }
    }
  }

  return true;
}

static_assert(AreNamedRangesConsistent(),
              "an option with named values has a range that does not match the number of names");

}  // namespace

/*! \endcond */
// The tables live in the source, where they can be constexpr and checked against the
// firmware at compile time. Hence these are defined here rather than in the header.
uint8_t GetNumberOfCommands() { return kNumberOfCommands; }

CommandType const& GetCommand(uint8_t index) { return kCommands[index]; }

CommandType const* FindCommandByNumber(uint8_t number) {
  for (CommandType const& command : kCommands) {
    if (command.number == number) {
      return &command;
    }
  }

  return nullptr;
}

CommandType const* FindRemoteProcedureCallCommand() {
  return FindCommandByNumber(utl::to_underlying(MsgCmdParser::CommandType::kRemoteProcedureCall));
}

OptionType const* FindOption(CommandType const& command, char short_name) {
  for (OptionType const& option : command.options) {
    if (option.short_name == short_name) {
      return &option;
    }
  }

  return nullptr;
}

}  // namespace message_catalog
