// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * The fixtures more than one case needs.
 *
 * inline throughout, so every case file can include this and still link, however many
 * translation units.
 */
#ifndef WORDCLOCK_TEST_CHECK_H_
#define WORDCLOCK_TEST_CHECK_H_

#include <gtest/gtest.h>

#include <array>
#include <ostream>
#include <string>

#include "Animations.h"
#include "Clock.h"
#include "ColorCycle.h"
#include "Display.h"
#include "DisplayManager.h"
#include "Pixels.h"
#include "RealTimeClock.h"
#include "utl/error.h"
#include "utl/status.h"
#include "utl/utility.h"

// A Print that keeps what it is given, for the printers below.
class StringPrint final : public Print {
 public:
  size_t write(uint8_t value) override {
    text.push_back(static_cast<char>(value));
    return 1u;
  }

  std::string text;
};

/*
 * GoogleTest's printers for Utl's errors, which it finds by argument-dependent lookup: a failed
 * EXPECT_EQ on a status then shows "ok" or the error as Utl prints it, group and code, where it
 * would otherwise show the object's bytes. A file whose checks compare a status or a code includes
 * this header: one that did not would instantiate GoogleTest's printer for the same type without
 * these, and the linker keeps either of the two.
 */
namespace utl {

inline void PrintTo(Status const& status, std::ostream* out) {
  StringPrint print;
  status.PrintTo(print);
  *out << print.text;
}

/*
 * A code, the other side of most of those comparisons, is printed as the status it makes. Through
 * operator<<, which GoogleTest falls back to: a PrintTo template for it would tie with
 * GoogleTest's own for any type, and the call would be ambiguous. One for the codes of Utl's
 * groups here, one for the firmware's, which are declared at global scope, there.
 */
template <typename Code>
auto operator<<(std::ostream& out, Code code) -> decltype(GetErrorTable(code), out) {
  PrintTo(Status{code}, &out);
  return out;
}

}  // namespace utl

template <typename Code>
auto operator<<(std::ostream& out, Code code) -> decltype(GetErrorTable(code), out) {
  utl::PrintTo(utl::Status{code}, &out);
  return out;
}

inline ClockWords WordsAt(uint8_t hour, uint8_t minute) {
  ClockWords words;
  EXPECT_TRUE(Clock::GetInstance().GetClockWords(hour, minute, words).IsOk())
      << "valid time must produce clock words";
  return words;
}

using PixelBufferType =
    std::array<Pixels::PixelType, static_cast<std::size_t>(PIXELS_NUMBER_OF_PIXELS)>;

inline PixelBufferType ReadPixels() {
  PixelBufferType pixels;

  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    pixels[index] = Pixels::GetInstance().GetPixel(index);
  }
  return pixels;
}

/* Pixel has no operator==, and comparing the three channels is all this needs. */
inline bool ArePixelsEqual(PixelBufferType const& left, PixelBufferType const& right) {
  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    if ((left[index].GetRed() != right[index].GetRed()) ||
        (left[index].GetGreen() != right[index].GetGreen()) ||
        (left[index].GetBlue() != right[index].GetBlue())) {
      return false;
    }
  }
  return true;
}

inline bool IsAnyPixelLit(PixelBufferType const& pixels) {
  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    if ((pixels[index].GetRed() != 0u) || (pixels[index].GetGreen() != 0u) ||
        (pixels[index].GetBlue() != 0u)) {
      return true;
    }
  }
  return false;
}

// What would reach the LEDs, which is not what ReadPixels() shows: that reads the buffer,
// and the brightness is folded in on the way out.
inline PixelBufferType ReadOutputPixels() {
  PixelBufferType pixels;

  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    pixels[index] = Pixels::GetInstance().GetOutputPixel(index);
  }
  return pixels;
}

// The difference is the whole of what switching the display off does, so a test that
// asked the buffer would see nothing.
inline bool IsAnyOutputPixelLit() {
  for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
    Pixels::PixelType const pixel{Pixels::GetInstance().GetOutputPixel(index)};

    if ((pixel.GetRed() != 0u) || (pixel.GetGreen() != 0u) || (pixel.GetBlue() != 0u)) {
      return true;
    }
  }
  return false;
}

/*
 * The first animation this build has, for a case that needs one and does not care which.
 * Naming one ties the case to the switch that compiles that animation in, and with the
 * cursor switched off the test suite stopped compiling.
 */
inline Animations::AnimationIdType FirstAnimation() {
  return static_cast<Animations::AnimationIdType>(
      utl::to_underlying(Animations::AnimationIdType::kNone) + 1u);
}

/*
 * The display as a new clock starts it: on, its output running, the default colour and
 * brightness, gamma correction and the night's dimming as they come, no colour cycle and no
 * animation, every pixel off and no current limit for them. A case that reads what reaches the
 * strip starts here, as a case before may have left any of it otherwise - a darker colour or a
 * full display's limit, dimmed for the night, rounds to an unlit strip.
 */
inline void StartFromADefaultDisplay() {
  Display& display{Display::GetInstance()};
  Animations& animations{Animations::GetInstance()};

  ColorCycle::GetInstance().SetIsActive(false);
  EXPECT_TRUE(animations.SetMode(Animations::ModeType::kFixed).IsOk()) << "fixed must be a mode";
  EXPECT_TRUE(animations.SetAnimation(Animations::AnimationIdType::kNone).IsOk())
      << "no animation must be selectable";
  display.ResumeOutput();
  display.Enable();
  display.ResetToDefaults();
  display.Clear();
  display.ApplyBrightness();
}

inline void SetTime(uint8_t hour, uint8_t minute, uint8_t second) {
  RealTimeClock::GetInstance().SetTime(ClockTime(hour, minute, second));
}

// More than one case needs a clock face on the display before it can say what changed
// about it, so it lives here rather than in whichever file got it first.
// Draws a time the way the clock does when no animation is selected: the reference every
// animation has to arrive at.
inline PixelBufferType DrawClockFace(uint8_t hour, uint8_t minute) {
  Display& display{Display::GetInstance()};

  display.Clear();
  EXPECT_TRUE(Clock::GetInstance().SetTime(hour, minute).IsOk())
      << "clock face time must be accepted";
  display.Show();
  return ReadPixels();
}

/*
 * The clock face of a time as the DisplayManager shows it, with its latch on that time's words:
 * a task in the same five-minute step leaves the face alone, and one in another step is a word
 * change. Through RefreshClock(), which draws whatever the latch held: a task draws nothing for
 * a word set the latch holds already, which a case before may have left in it.
 */
inline PixelBufferType ShowClockFace(uint8_t hour, uint8_t minute) {
  SetTime(hour, minute, 0u);
  EXPECT_TRUE(DisplayManager::GetInstance().RefreshClock().IsOk())
      << "the clock face must be shown";
  return ReadPixels();
}

#endif  // WORDCLOCK_TEST_CHECK_H_
