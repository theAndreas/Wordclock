// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the matrix animation.
 */

#include "AnimationMatrix.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "Display/display_words.h"

void AnimationMatrix::Init() {
  Animation::Init(StateType::kIdle);
  /* a run in ModeType::kFixed starts from here without the animation being made anew */
  Reset();
}

utl::Status AnimationMatrix::SetTime(byte hour, byte minute) {
  // The words first, as a running animation takes the newer time and ends on it.
  utl::Status return_value{Clock::GetInstance().GetClockWords(hour, minute, clock_words_table_)};
  if (return_value.IsOk() && (state_ != StateType::kIdle)) {
    return_value = AnimationError::kBusy;
  }

  if (return_value.IsOk()) {
    /* derives the start frames from the time, so word changes vary the rain pattern */
    seed_ = static_cast<byte>((hour * kMinutesPerHour) + minute);
    frame_counter_ = 0u;
    // no clear here: the previous time stays visible below the drops and is eaten
    // by the rain while it falls
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationMatrix::Task() {
  if (state_ == StateType::kSetTime) {
    SetTimeTask();
  }
}

void AnimationMatrix::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  frame_counter_ = 0u;
  seed_ = 0u;
}

void AnimationMatrix::SetTimeTask() {
  if (frame_counter_ < kNumberOfFrames) {
    for (uint_fast8_t column{0u}; column < DISPLAY_NUMBER_OF_COLUMNS; column++) {
      /* before its start frame the column still shows the previous time */
      byte const start = StartFrame(static_cast<byte>(column));
      if (frame_counter_ >= start) {
        DrawColumn(static_cast<byte>(column), frame_counter_ - start);
      }
    }
    frame_counter_++;
  } else {
    // also puts the letters back into the normal display color, which the drops
    // drew over
    FinishWithClockWords(clock_words_table_);
    Reset();
  }
}

void AnimationMatrix::DrawColumn(byte column, byte head) {
  /* the head is the brightest pixel of a drop, it may already have left the display */
  if (head < DISPLAY_NUMBER_OF_ROWS) {
    Display::GetInstance().SetPixel(column, head);
  }

  /*
   * Everything above the head is the trail. Two rows share one fade step, so the
   * trail is twice as long as there are intensity steps, and the intensity falls
   * with 1/step. Rows below the head are left alone, they still show the previous
   * time until the drop arrives.
   */
  for (uint_fast8_t row{0u}; (row < head) && (row < DISPLAY_NUMBER_OF_ROWS); row++) {
    byte const distance = static_cast<byte>(head - row);
    byte const fade_step = static_cast<byte>((distance + 1u) / 2u);

    if (IsPixelPartOfClockWords(clock_words_table_, column, static_cast<byte>(row)) &&
        (fade_step > kRevealFadeStep)) {
      // letter of the new time, deep enough in the trail: it stays from now on
      // because it is drawn without a brightness in every following frame
      Display::GetInstance().SetPixel(column, static_cast<byte>(row));
    } else if (fade_step > kTrailFadeSteps) {
      /* end of the trail, everything above the drop is dark again */
      Display::GetInstance().ClearPixel(column, static_cast<byte>(row));
    } else {
      Display::GetInstance().SetPixel(column, static_cast<byte>(row),
                                      static_cast<byte>(kTrailBrightness / fade_step));
    }
  }
}

byte AnimationMatrix::StartFrame(byte column) const {
  /*
   * Calculated instead of stored: an array of start frames would be the largest
   * member of this class and would grow the animations' variant, while the rain does
   * not need real randomness.
   * A plain linear formula would not do, because modulo arithmetic turns it into a
   * constant step between neighbouring columns, which shows up as a marching
   * diagonal instead of rain. Two multiplications with an xor fold in between
   * scatter the columns as well as a random generator would.
   */
  byte hash = static_cast<byte>((column + seed_) * kStartFrameHashFactor);
  hash ^= static_cast<byte>(hash >> 4u);
  hash = static_cast<byte>(hash * kStartFrameHashFactor);

  // scaled by multiplication instead of a modulo: 256 is not a multiple of
  // kMaxStartDelay, so a modulo would favour the lower start frames
  return static_cast<byte>((static_cast<unsigned>(hash) * kMaxStartDelay) >> 8u);
}
