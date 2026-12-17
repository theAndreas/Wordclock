// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * What the tests of the animations that fade only the letters that change share: the two clock
 * faces of a word change, and the letters of the display counted against them by their kind and
 * their level.
 *
 * inline throughout, as clock_face.h, so every test file can include this and still link.
 */
#ifndef WORDCLOCK_TEST_SUPPORT_LETTER_STAND_H_
#define WORDCLOCK_TEST_SUPPORT_LETTER_STAND_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>
#include <cstddef>

#include "Animations.h"
#include "Pixels.h"
#include "test/support/clock_face.h"

// The base of the fixtures of those tests.
class LetterStandTest : public testing::Test {
 protected:
  // The clock face a change starts from and the one it ends on.
  struct FacesType {
    PixelBufferType previous;
    PixelBufferType target;
  };

  // What a letter is to a change: lit in neither face, in both, in the previous one alone, or in
  // the target alone.
  enum class KindType : uint8_t { kNeither, kStaying, kGoing, kComing };

  // How bright a letter on the display is against its face: dark, dimmed below the face's
  // brightness, or at it.
  enum class LevelType : uint8_t { kDark, kDimmed, kFull };

  // How many letters of each kind the two faces have.
  struct ChangeType {
    unsigned staying{0u};
    unsigned going{0u};
    unsigned coming{0u};
  };

  // The letters on the display, counted by their kind and their level.
  class StandType {
   public:
    void Add(KindType kind, LevelType level) { counts_[Index(kind)][Index(level)]++; }
    [[nodiscard]] unsigned Count(KindType kind, LevelType level) const {
      return counts_[Index(kind)][Index(level)];
    }

   private:
    template <typename Enum>
    static std::size_t Index(Enum value) {
      return static_cast<std::size_t>(value);
    }

    std::array<std::array<unsigned, 3u>, 4u> counts_{};
  };

  static unsigned Intensity(Pixels::PixelType const& pixel) {
    return static_cast<unsigned>(pixel.GetRed()) + pixel.GetGreen() + pixel.GetBlue();
  }

  static KindType ToKind(FacesType const& faces, uint8_t index) {
    bool const was_lit{Intensity(faces.previous[index]) != 0u};
    bool const will_be_lit{Intensity(faces.target[index]) != 0u};

    if (was_lit) {
      return will_be_lit ? KindType::kStaying : KindType::kGoing;
    }
    return will_be_lit ? KindType::kComing : KindType::kNeither;
  }

  static LevelType ToLevel(unsigned is, unsigned full) {
    if (is == 0u) {
      return LevelType::kDark;
    }
    return (is < full) ? LevelType::kDimmed : LevelType::kFull;
  }

  static ChangeType CountChange(FacesType const& faces) {
    ChangeType change;

    for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
      KindType const kind{ToKind(faces, index)};
      change.staying += (kind == KindType::kStaying) ? 1u : 0u;
      change.going += (kind == KindType::kGoing) ? 1u : 0u;
      change.coming += (kind == KindType::kComing) ? 1u : 0u;
    }
    return change;
  }

  static StandType ReadStand(FacesType const& faces) {
    PixelBufferType const now{ReadPixels()};
    StandType stand;

    for (uint8_t index{0u}; index < PIXELS_NUMBER_OF_PIXELS; index++) {
      KindType const kind{ToKind(faces, index)};
      // A letter that goes is measured against the face it leaves, every other against the
      // target.
      PixelBufferType const& face{(kind == KindType::kGoing) ? faces.previous : faces.target};
      stand.Add(kind, ToLevel(Intensity(now[index]), Intensity(face[index])));
    }
    return stand;
  }

  static void RunSteps(int steps) {
    for (int step{0}; step < steps; step++) {
      Animations::GetInstance().Task(true);
    }
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_LETTER_STAND_H_
