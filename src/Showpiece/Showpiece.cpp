// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Starts, steps and stops the piece that was chosen.
 */

#include "Showpiece.h"

#include "Display.h"

void Showpiece::Start(PieceType piece) {
  Stop();
  piece_ = piece;
  is_running_ = true;

  switch (piece_) {
    case PieceType::kRainbow:
      rainbow_.Start();
      break;
    case PieceType::kHeartbeat:
      heartbeat_.Start();
      break;
    default:
      fireworks_.Start();
      break;
  }
}

/*
 * Cleared rather than left to whoever draws next: a text would push the last picture out letter by
 * letter, and the rainbow's pixels have colours that the display does not know.
 */
void Showpiece::Stop() {
  if (!is_running_) {
    return;
  }
  is_running_ = false;
  Display::GetInstance().Clear();
}

void Showpiece::Task() {
  if (!is_running_) {
    return;
  }

  switch (piece_) {
    case PieceType::kRainbow:
      rainbow_.Step();
      break;
    case PieceType::kHeartbeat:
      heartbeat_.Step();
      break;
    default:
      fireworks_.Step();
      break;
  }
  static_cast<void>(Display::GetInstance().Show());
}
