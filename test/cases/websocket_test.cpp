// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The web socket protocol, against the RFCs rather than against a browser.

#include "sim/WebSocket.h"

#include <gtest/gtest.h>  // NOLINT(build/include_order)

#include <array>        // NOLINT(build/include_order)
#include <iomanip>      // NOLINT(build/include_order)
#include <ios>          // NOLINT(build/include_order)
#include <sstream>      // NOLINT(build/include_order)
#include <string>       // NOLINT(build/include_order)
#include <string_view>  // NOLINT(build/include_order)

#include "test/support/printers.h"
#include "utl/bit.h"
#include "utl/span.h"

namespace {
std::string ToSha1Hex(std::string const& message) {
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

std::string ToBase64(std::string const& text) {
  return WebSocket::ConvertToBase64(
      utl::span<uint8_t const>{reinterpret_cast<uint8_t const*>(text.data()), text.size()});
}

// A text frame as a browser sends it: final, masked, and with a mask that is not zeros,
// which would leave a decoder that unmasks wrongly undetected.
std::string ToClientFrame(std::string const& payload) {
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

std::string ToServerFrame(std::string const& payload) {
  return WebSocket::EncodeFrame(false, payload);
}

}  // namespace

/*
 * The examples of FIPS 180-2, appendix A, the last one two blocks long - and the RFC 4648
 * examples for base64, one for every length the last group can have. Then the example of
 * RFC 6455 section 1.3, which names its answer and so checks both together.
 */
TEST(WebSocketTest, HashAndEncoding) {
  EXPECT_EQ(ToSha1Hex(""), "da39a3ee5e6b4b0d3255bfef95601890afd80709")
      << "SHA-1 of the empty message";
  EXPECT_EQ(ToSha1Hex("abc"), "a9993e364706816aba3e25717850c26c9cd0d89d")
      << "SHA-1 of a one-block message";
  EXPECT_EQ(ToSha1Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
            "84983e441c3bd26ebaae4aa1f95129e5e54670f1")
      << "SHA-1 of a two-block message";

  EXPECT_TRUE(ToBase64("").empty()) << "base64 of nothing is nothing";
  EXPECT_EQ(ToBase64("f"), "Zg==") << "base64 pads one byte with two '='";
  EXPECT_EQ(ToBase64("fo"), "Zm8=") << "base64 pads two bytes with one '='";
  EXPECT_EQ(ToBase64("foo"), "Zm9v") << "base64 of a whole group has no padding";
  EXPECT_EQ(ToBase64("foobar"), "Zm9vYmFy") << "base64 of two whole groups";

  EXPECT_EQ(WebSocket::ConvertKeyToAcceptKey("dGhlIHNhbXBsZSBub25jZQ=="),
            "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=")
      << "the accept key must match RFC 6455's example";
}

// Header names are case-insensitive, and a browser may put more than one space after the
// colon.
TEST(WebSocketTest, Handshake) {
  std::string answer;

  EXPECT_TRUE(WebSocket::GetHandshakeAnswer(
      "GET /ws HTTP/1.1\r\nSEC-WEBSOCKET-KEY:   dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n", answer))
      << "the key must be found in any case";
  EXPECT_EQ(answer.compare(0u, 13u, "HTTP/1.1 101 "), 0) << "the answer switches protocols";
  EXPECT_NE(answer.find("Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n"),
            std::string::npos)
      << "the answer carries the accept key";
  EXPECT_TRUE((answer.size() >= 4u) && (answer.substr(answer.size() - 4u) == "\r\n\r\n"))
      << "the answer ends its headers";

  EXPECT_FALSE(WebSocket::GetHandshakeAnswer("GET /ws HTTP/1.1\r\nHost: localhost\r\n\r\n", answer))
      << "a request without a key is no handshake";
}

// 125 bytes is the longest payload whose length fits in the second byte; a display frame is
// past it and takes the 16-bit length.
TEST(WebSocketTest, EncodesBothLengths) {
  std::string const short_frame = ToServerFrame(std::string(125u, 'x'));
  EXPECT_EQ(short_frame.size(), (2u + 125u)) << "a short frame has a two-byte header";
  EXPECT_EQ(static_cast<uint8_t>(short_frame[0]), 0x81u)
      << "a text frame is final and has the text opcode";
  EXPECT_EQ(static_cast<uint8_t>(short_frame[1]), 125u)
      << "and carries its length in the second byte";

  std::string const long_frame = ToServerFrame(std::string(330u, 'x'));
  EXPECT_EQ(long_frame.size(), (4u + 330u)) << "a long frame has a four-byte header";
  EXPECT_EQ(static_cast<uint8_t>(long_frame[1]), 126u) << "and says so in the second byte";
  EXPECT_TRUE((static_cast<uint8_t>(long_frame[2]) == (330u / 256u)) &&
              (static_cast<uint8_t>(long_frame[3]) == (330u % 256u)))
      << "and carries its length big-endian in the next two";
  EXPECT_EQ(long_frame.substr(4u), std::string(330u, 'x')) << "the payload follows unmasked";

  std::array const bytes{'\x01', '\x02'};
  std::string const binary =
      WebSocket::EncodeFrame(true, std::string_view{bytes.data(), bytes.size()});
  EXPECT_EQ(static_cast<uint8_t>(binary[0]), 0x82u) << "a binary frame has the binary opcode";
}

TEST(WebSocketTest, DecodesWhatABrowserSends) {
  std::string payload;
  uint8_t opcode{0u};

  std::string buffer = ToClientFrame("2 0");
  EXPECT_TRUE(WebSocket::DecodeFrame(buffer, opcode, payload)) << "a whole masked frame decodes";
  EXPECT_EQ(opcode, WebSocket::kTextOpcode) << "as text";
  EXPECT_EQ(payload, "2 0") << "and unmasked";
  EXPECT_TRUE(buffer.empty()) << "and is taken out of the buffer";

  buffer = ToClientFrame(std::string(200u, 'x'));
  EXPECT_TRUE(WebSocket::DecodeFrame(buffer, opcode, payload) &&
              (payload == std::string(200u, 'x')))
      << "a frame with the 16-bit length decodes";

  // A frame may arrive over several reads; until it is whole, nothing is taken from the
  // buffer.
  std::string const frame = ToClientFrame("hello");
  buffer.clear();
  for (size_t index{0u}; (index + 1u) < frame.size(); index++) {
    buffer.push_back(frame[index]);
    if (WebSocket::DecodeFrame(buffer, opcode, payload) || (buffer.size() != (index + 1u))) {
      EXPECT_TRUE(false) << "a partial frame must stay in the buffer undecoded";
      break;
    }
  }
  buffer.push_back(frame.back());
  EXPECT_TRUE(WebSocket::DecodeFrame(buffer, opcode, payload) && (payload == "hello"))
      << "the last byte completes it";

  /* Two frames in one read come out one at a time, in order. */
  buffer = ToClientFrame("first") + ToClientFrame("second");
  EXPECT_TRUE(WebSocket::DecodeFrame(buffer, opcode, payload) && (payload == "first"))
      << "the first frame first";
  EXPECT_TRUE(WebSocket::DecodeFrame(buffer, opcode, payload) && (payload == "second"))
      << "then the second";
  EXPECT_FALSE(WebSocket::DecodeFrame(buffer, opcode, payload)) << "then nothing";

  /* Kept, a frame announcing a 64-bit length would block every frame behind it. */
  buffer = std::string("\x81\xFF", 2u) + std::string(12u, '\0');
  EXPECT_FALSE(WebSocket::DecodeFrame(buffer, opcode, payload)) << "a 64-bit length is refused";
  EXPECT_TRUE(buffer.empty()) << "and dropped";

  buffer = ToServerFrame(std::string(330u, 'y'));
  EXPECT_TRUE(WebSocket::DecodeFrame(buffer, opcode, payload) &&
              (payload == std::string(330u, 'y')))
      << "what encodeFrame() writes decodes again";
}
