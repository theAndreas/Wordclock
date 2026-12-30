// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The fireworks: rockets that rise over the display and burst.
 */

#ifndef WORDCLOCK_SRC_SHOWPIECE_FIREWORKS_H_
#define WORDCLOCK_SRC_SHOWPIECE_FIREWORKS_H_

#include <stdint.h>

#include "utl/array.h"

/*!
 * \brief The fireworks: two rockets at a time rise from the bottom of the display, burst into a
 *        ring of sparks that grows and fades, and make way for the next.
 *
 * Unlike an animation it leads to no time: it runs from Start() until Stop(), and what it leaves
 * on the display is for its caller to draw over. OverlayShowpiece starts and stops it.
 *
 * The rockets are in the colour of the display, the colour cycle's while that runs. Where one
 * rises and how high follows a fixed row of places, so that each start shows the same fireworks.
 */
class Fireworks {
 public:
  /*! \brief Returns the one fireworks. */
  static Fireworks& GetInstance() {
    static Fireworks singleton_instance;
    return singleton_instance;
  }

  /*! \brief Not copied: GetInstance() hands out the one there is. */
  Fireworks(Fireworks const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Fireworks& operator=(Fireworks const&) = delete;

  /*! \brief Returns whether the fireworks run: from Start() until Stop(). */
  [[nodiscard]] bool IsRunning() const { return is_running_; }

  /*! \brief Returns the scheduler ticks between two steps, 0 for none. */
  [[nodiscard]] uint8_t GetTaskCycle() const { return task_cycle_; }

  /*!
   * \brief Sets the scheduler ticks between two steps.
   *
   * \param[in] cycle The ticks; at 0 the scheduler does not call Task(), and the fireworks stand.
   */
  void SetTaskCycle(uint8_t cycle) { task_cycle_ = cycle; }

  /*!
   * \brief Starts the fireworks from their first rocket, also while they run.
   *
   * It draws nothing itself.
   */
  void Start();

  /*! \brief Stops the fireworks; the display keeps what the last step drew. */
  void Stop() { is_running_ = false; }

  /*!
   * \brief Takes one step of the fireworks and shows the display; does nothing while they are
   *        stopped.
   *
   * A step clears the display, draws each rocket where it is and moves it on. A rocket rises a
   * row a step. Where it is at its height it bursts, and the ring of its sparks grows by a pixel
   * a step while it fades; then the next rocket starts in its place.
   */
  void Task();

 private:
  static constexpr uint8_t kNumberOfRockets{2u};
  static constexpr uint8_t kTaskCycleInitValue{1u};

  struct RocketType {
    /* The steps until it starts, so that the two do not burst together */
    uint8_t delay;
    uint8_t column;
    /* The row it bursts in */
    uint8_t apex_row;
    /* The row it is in while it rises */
    uint8_t row;
    /* The radius of its sparks in pixels, 0 while it rises */
    uint8_t radius;
  };

  utl::array<RocketType, kNumberOfRockets> rockets_{};
  /* The rockets launched since the start, which decides where the next one rises */
  uint8_t launched_{0u};
  uint8_t task_cycle_{kTaskCycleInitValue};
  bool is_running_{false};

  constexpr Fireworks() = default;
  ~Fireworks() = default;

  void Launch(RocketType& rocket, uint8_t delay);
  void StepRocket(RocketType& rocket);
  static void DrawSparks(RocketType const& rocket);
  static bool IsSpark(RocketType const& rocket, uint8_t column, uint8_t row);
};

#endif  // WORDCLOCK_SRC_SHOWPIECE_FIREWORKS_H_
