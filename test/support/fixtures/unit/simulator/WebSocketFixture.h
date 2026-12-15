// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/simulator/WebSocketTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SIMULATOR_WEBSOCKETFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SIMULATOR_WEBSOCKETFIXTURE_H_

#include <gtest/gtest.h>
#include <stdint.h>

#include <array>
#include <cstddef>
#include <iomanip>
#include <ios>
#include <sstream>
#include <string>

#include "sim/WebSocket.h"
#include "utl/bit.h"
#include "utl/span.h"

// The digests and frames of the tests, written as the standards and a browser write them.
class WebSocketTest : public testing::Test {
 protected:
  static std::string ToSha1Hex(std::string const& message) {
    std::array<uint8_t, WebSocket::kSha1Length> digest{};
    std::ostringstream text;

    WebSocket::CalculateSha1(message, digest);
    text << std::hex << std::setfill('0');
    for (uint8_t const byte : digest) {
      // Widened, as a uint8_t would go out as a character rather than as a number.
      text << std::setw(2) << static_cast<unsigned>(byte);
    }
    return text.str();
  }

  static std::string ToBase64(std::string const& text) {
    return WebSocket::ConvertToBase64(
        utl::span<uint8_t const>{reinterpret_cast<uint8_t const*>(text.data()), text.size()});
  }

  // A text frame as a browser sends it: final, masked, and with a mask that is not zeros,
  // which would leave a decoder that unmasks wrongly undetected.
  static std::string ToClientFrame(std::string const& payload) {
    using ByteBits = utl::Bit<uint8_t>;
    // The flag of a masked frame, which a client's always is, in its second byte.
    static constexpr uint8_t kMasked{0x80u};
    std::array<uint8_t, 4u> const mask{{0x12u, 0x34u, 0x56u, 0x78u}};
    std::string frame;

    frame.push_back(static_cast<char>(0x81));
    if (payload.size() < 126u) {
      frame.push_back(
          static_cast<char>(ByteBits::Combine(kMasked, static_cast<uint8_t>(payload.size()))));
    } else {
      frame.push_back(static_cast<char>(ByteBits::Combine(kMasked, 126u)));
      // The high byte first; the casts keep the low byte of what they are given.
      frame.push_back(static_cast<char>(utl::Bit<size_t>::ShiftDown(payload.size(), 8u)));
      frame.push_back(static_cast<char>(payload.size()));
    }
    frame.append(reinterpret_cast<char const*>(mask.data()), mask.size());
    for (size_t index{0u}; index < payload.size(); index++) {
      frame.push_back(static_cast<char>(
          ByteBits::ToggleBitGroup(static_cast<uint8_t>(payload[index]), mask[index % 4u])));
    }
    return frame;
  }

  static std::string ToServerFrame(std::string const& payload) {
    return WebSocket::EncodeFrame(false, payload);
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SIMULATOR_WEBSOCKETFIXTURE_H_
