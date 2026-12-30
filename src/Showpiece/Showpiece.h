// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The showpiece: runs one of the pieces that show for their own sake.
 */

#ifndef WORDCLOCK_SRC_SHOWPIECE_SHOWPIECE_H_
#define WORDCLOCK_SRC_SHOWPIECE_SHOWPIECE_H_

#include <stdint.h>

#include "Fireworks.h"
#include "Heartbeat.h"
#include "Rainbow.h"

/*!
 * \brief The showpiece: runs the fireworks, the rainbow or the heartbeat.
 *
 * Unlike an animation a piece leads to no time: it runs from Start() until Stop(), and the clock is
 * for its caller to bring back. OverlayShowpiece starts and stops it.
 */
class Showpiece {
 public:
  /*! \brief The pieces, in the order that command 17 numbers them. */
  enum class PieceType : uint8_t {
    kFireworks,     /*!< Fireworks. */
    kRainbow,       /*!< Rainbow. */
    kHeartbeat,     /*!< Heartbeat. */
    kNumberOfPieces /*!< The number of pieces; not a piece itself. */
  };

  /*! \brief The number of pieces. */
  static constexpr uint8_t kNumberOfPieces{static_cast<uint8_t>(PieceType::kNumberOfPieces)};

  /*! \brief Returns the one showpiece. */
  static Showpiece& GetInstance() {
    static Showpiece singleton_instance;
    return singleton_instance;
  }

  /*! \brief Not copied: GetInstance() hands out the one there is. */
  Showpiece(Showpiece const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Showpiece& operator=(Showpiece const&) = delete;

  /*!
   * \brief Returns whether `piece` is one of the pieces.
   *
   * \param[in] piece The piece.
   * \return True if it lies below PieceType::kNumberOfPieces.
   */
  static constexpr bool IsPieceValid(PieceType piece) { return piece < PieceType::kNumberOfPieces; }

  /*! \brief Returns whether a piece runs: from Start() until Stop(). */
  [[nodiscard]] bool IsRunning() const { return is_running_; }

  /*! \brief Returns the scheduler ticks between two steps, 0 for none. */
  [[nodiscard]] uint8_t GetTaskCycle() const { return task_cycle_; }

  /*!
   * \brief Sets the scheduler ticks between two steps.
   *
   * \param[in] cycle The ticks; at 0 the scheduler does not call Task(), and the piece stands.
   */
  void SetTaskCycle(uint8_t cycle) { task_cycle_ = cycle; }

  /*!
   * \brief Starts `piece` from its first step, also while one runs.
   *
   * It draws nothing itself.
   *
   * \param[in] piece The piece, one that IsPieceValid() takes.
   */
  void Start(PieceType piece);

  /*! \brief Stops the piece and clears the display; does nothing while none runs. */
  void Stop();

  /*!
   * \brief Draws the next step of the piece and shows the display; does nothing while none runs.
   */
  void Task();

 private:
  static constexpr uint8_t kTaskCycleInitValue{1u};

  Fireworks fireworks_{};
  Rainbow rainbow_{};
  Heartbeat heartbeat_{};
  PieceType piece_{PieceType::kFireworks};
  uint8_t task_cycle_{kTaskCycleInitValue};
  bool is_running_{false};

  constexpr Showpiece() = default;
  ~Showpiece() = default;
};

#endif  // WORDCLOCK_SRC_SHOWPIECE_SHOWPIECE_H_
