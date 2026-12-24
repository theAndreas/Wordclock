// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * What tests of more than one file do to the display and read off it: start it as a new clock
 * starts it, draw a clock face, read the pixels of the buffer and those that reach the strip.
 *
 * inline throughout, so every test file can include this and still link, however many
 * translation units.
 */
#ifndef WORDCLOCK_TEST_SUPPORT_CLOCK_FACE_H_
#define WORDCLOCK_TEST_SUPPORT_CLOCK_FACE_H_

#include <gtest/gtest.h>

#include <array>
#include <cstddef>

#include "Animations.h"
#include "Clock.h"
#include "ColorCycle.h"
#include "Display.h"
#include "DisplayManager.h"
#include "Pixels.h"
#include "RealTimeClock.h"
#include "utl/utility.h"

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

inline bool IsPixelLit(PixelBufferType const& pixels, uint8_t index) {
  return (pixels[index].GetRed() != 0u) || (pixels[index].GetGreen() != 0u) ||
         (pixels[index].GetBlue() != 0u);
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

// Runs the current animation to its end, and says how many steps it took.
inline int RunAnimationToItsEnd() {
  Animations& animations{Animations::GetInstance()};
  int ticks{0};

  while ((animations.GetState() == Animations::StateType::kPending) && (ticks < 5000)) {
    animations.Task(true);
    ticks++;
  }
  return ticks;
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

/*
 * More than one case needs a clock face on the display before it can say what changed
 * about it, so it lives here rather than in whichever file got it first.
 * Draws a time the way the clock does when no animation is selected: the reference every
 * animation has to arrive at.
 */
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

#endif  // WORDCLOCK_TEST_SUPPORT_CLOCK_FACE_H_
