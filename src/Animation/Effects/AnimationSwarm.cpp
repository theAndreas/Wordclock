// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The steps of the swarm animation.
 */

#include "AnimationSwarm.h"

#include "Display.h"
#include "Display/display_words.h"
#include "utl/inplace_vector.h"
#include "utl/min_max.h"

void AnimationSwarm::Init() {
  Animation::Init(StateType::kIdle);
  Reset();
}

utl::Status AnimationSwarm::SetTime(uint8_t hour, uint8_t minute) {
  utl::Status const return_value{TakeTime(hour, minute, clock_words_table_)};
  if (return_value.IsOk()) {
    for (uint_fast8_t index{0u}; index < DISPLAY_NUMBER_OF_LEDS; index++) {
      previous_.set(index, Display::GetInstance().GetPixel(static_cast<uint8_t>(index)));
    }
    step_ = 0u;
    state_ = StateType::kSetTime;
  }
  return return_value;
}

void AnimationSwarm::Task() {
  if (state_ == StateType::kSetTime) {
    SetTimeTask();
  }
}

void AnimationSwarm::Reset() {
  clock_words_table_.fill(display_words::WordIdType::kNone);
  previous_.reset();
  step_ = 0u;
}

void AnimationSwarm::SetTimeTask() {
  step_++;
  if (previous_.none() || (step_ >= kSteps)) {
    FinishWithClockWords(clock_words_table_);
  } else {
    DrawSwarm();
  }
}

void AnimationSwarm::DrawSwarm() const {
  // The pixels of the letters that leave and of the places they go to, each in order. Listed for
  // the step alone: kept, the lists would be the largest member of any animation.
  utl::inplace_vector<uint8_t, DISPLAY_NUMBER_OF_LEDS> starts{};
  utl::inplace_vector<uint8_t, DISPLAY_NUMBER_OF_LEDS> ends{};
  for (uint_fast8_t position{0u}; position < DISPLAY_NUMBER_OF_LEDS; position++) {
    auto const index{static_cast<uint8_t>(position)};
    // Room for every pixel, so neither list can be full.
    if (previous_[index]) {
      static_cast<void>(starts.push_back(index));
    }
    if (IsPixelPartOfClockWords(clock_words_table_, index)) {
      static_cast<void>(ends.push_back(index));
    }
  }

  Display& display{Display::GetInstance()};
  display.Clear();
  // The side with fewer letters gives some of them twice, spread evenly over it.
  auto const letters{static_cast<uint_fast16_t>(utl::Max(starts.size(), ends.size()))};
  for (uint_fast16_t letter{0u}; letter < letters; letter++) {
    WayType const way{starts[(letter * starts.size()) / letters],
                      ends[(letter * ends.size()) / letters]};
    // Between two pixels of the grid: the write cannot fail.
    static_cast<void>(display.SetPixel(ToPlaceOnWay(way)));
  }
}

uint8_t AnimationSwarm::ToPlaceOnWay(WayType way) const {
  uint8_t const column{Display::IndexToColumn(way.from)};
  uint8_t const row{Display::IndexToRow(way.from)};
  auto const across{static_cast<int8_t>(Display::IndexToColumn(way.to) - column)};
  auto const down{static_cast<int8_t>(Display::IndexToRow(way.to) - row)};
  return Display::ColumnAndRowToIndex(static_cast<uint8_t>(column + ToPartOfWay(across)),
                                      static_cast<uint8_t>(row + ToPartOfWay(down)));
}

int8_t AnimationSwarm::ToPartOfWay(int8_t distance) const {
  return static_cast<int8_t>((distance * static_cast<int>(step_)) / static_cast<int>(kSteps));
}
