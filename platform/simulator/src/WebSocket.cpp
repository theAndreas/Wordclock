// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The web socket protocol, as far as the two pages need it.
 *
 * SHA-1 and base64 are here for one reason only: RFC 6455 makes the handshake answer the base64 of
 * the SHA-1 of the client's key and a fixed string. There is nothing to choose about either, so
 * they are written out rather than pulled in - a dependency for eighty lines of arithmetic would be
 * a worse trade in a build that otherwise needs only wxWidgets.
 *
 * No other use, and in particular not a security one: this is a checksum a browser demands, not a
 * secret.
 */

#include "sim/WebSocket.h"

bool WebSocket::GetHandshakeAnswer(std::string const& request, std::string& answer) {
  std::string key;

  if (!GetKey(request, key)) {
    return false;
  }

  answer =
      "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
      "Sec-WebSocket-Accept: " +
      ConvertKeyToAcceptKey(key) + "\r\n\r\n";
  return true;
}

std::string WebSocket::EncodeFrame(bool is_binary, char const* payload, size_t length) {
  std::string frame;

  frame.push_back(static_cast<char>(is_binary ? kFinalBinaryFrame : kFinalTextFrame));
  if (length < kLength16Bit) {
    frame.push_back(static_cast<char>(length));
  } else {
    frame.push_back(static_cast<char>(kLength16Bit));
    frame.push_back(static_cast<char>((length >> 8) & 0xFFu));
    frame.push_back(static_cast<char>(length & 0xFFu));
  }
  frame.append(payload, length);
  return frame;
}

// A browser masks every frame it sends, each byte by one of the four of the key in turn.
void WebSocket::Unmask(std::string& payload, char const* key) {
  for (size_t index{0u}; index < payload.size(); index++) {
    payload[index] = static_cast<char>(static_cast<uint8_t>(payload[index]) ^
                                       static_cast<uint8_t>(key[index % kMaskLength]));
  }
}

bool WebSocket::DecodeFrame(std::string& buffer, uint8_t& opcode, std::string& payload) {
  if (buffer.size() < kHeaderLength) {
    return false;
  }

  auto const first{static_cast<uint8_t>(buffer[0])};
  auto const second{static_cast<uint8_t>(buffer[1])};
  size_t const mask = ((second & kMaskFlag) != 0u) ? kMaskLength : 0u;
  size_t length = second & kLengthMask;
  size_t offset = kHeaderLength;

  if (length == kLength64Bit) {
    /*
     * A command is never this long, and a browser that says so is not one this serves.
     * Dropping what arrived is better than trying to read it - and better than keeping
     * it, which would leave every later frame stuck behind this one.
     */
    buffer.clear();
    return false;
  }
  if (length == kLength16Bit) {
    if (buffer.size() < kHeaderLength16Bit) {
      return false;
    }
    length = (static_cast<size_t>(static_cast<uint8_t>(buffer[2])) << 8) |
             static_cast<uint8_t>(buffer[3]);
    offset = kHeaderLength16Bit;
  }
  if (buffer.size() < (offset + mask + length)) {
    return false;
  }

  payload.assign(buffer, offset + mask, length);
  if (mask > 0u) {
    Unmask(payload, &buffer[offset]);
  }

  opcode = first & kOpcodeMask;
  buffer.erase(0u, offset + mask + length);
  return true;
}

std::string WebSocket::ConvertKeyToAcceptKey(std::string const& key) {
  uint8_t digest[kSha1Length];

  CalculateSha1(key + kGuid, digest);
  return ConvertToBase64(digest, sizeof(digest));
}

void WebSocket::CalculateSha1(std::string const& message, uint8_t* digest) {
  // SHA-1's initial hash value, FIPS 180-4 5.3.1.
  // NOLINTNEXTLINE(readability-magic-numbers)
  uint32_t state[kSha1StateLength]{0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
  std::string const padded = PadSha1Message(message);

  for (size_t offset = 0u; offset < padded.size(); offset += kSha1BlockLength) {
    ProcessSha1Block(reinterpret_cast<uint8_t const*>(&padded[offset]), state);
  }
  for (size_t word = 0u; word < kSha1StateLength; word++) {
    for (size_t byte = 0u; byte < 4u; byte++) {
      // The most significant byte first.
      digest[(word * 4u) + byte] = static_cast<uint8_t>(state[word] >> (8u * (3u - byte)));
    }
  }
}

std::string WebSocket::ConvertToBase64(uint8_t const* bytes, size_t length) {
  static constexpr char kAlphabet[]{
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"};
  // Three bytes of the input are four characters of six bits each, the first in the top bits.
  static constexpr unsigned kSextetBits{6u};
  static constexpr uint32_t kSextetMask{0x3Fu};
  std::string encoded;

  for (size_t offset = 0u; offset < length; offset += 3u) {
    size_t const remaining = length - offset;
    uint32_t group{0u};

    // The three bytes, the first in the top; a missing one is zero.
    for (uint_fast8_t index{0u}; index < 3u; index++) {
      group <<= 8u;
      if (index < remaining) {
        group |= static_cast<uint32_t>(bytes[offset + index]);
      }
    }

    encoded.push_back(kAlphabet[(group >> (3u * kSextetBits)) & kSextetMask]);
    encoded.push_back(kAlphabet[(group >> (2u * kSextetBits)) & kSextetMask]);
    encoded.push_back((remaining > 1u) ? kAlphabet[(group >> kSextetBits) & kSextetMask] : '=');
    encoded.push_back((remaining > 2u) ? kAlphabet[group & kSextetMask] : '=');
  }
  return encoded;
}

/*
 * Finds the browser's key in a request; false, with `key` left as it was, if the request has
 * no such header or no line end behind it. Searched in a lowered copy, because header names are
 * case-insensitive, and returned from the request itself, because the key is not.
 */
bool WebSocket::GetKey(std::string const& request, std::string& key) {
  std::string lowered(request);
  // ASCII alone, which header names are, and not tolower()'s locale.
  for (char& character : lowered) {
    if ((character >= 'A') && (character <= 'Z')) {
      character = static_cast<char>(character - 'A' + 'a');
    }
  }

  size_t const found = lowered.find(kKeyHeader);
  if (found == std::string::npos) {
    return false;
  }

  size_t start = found + sizeof(kKeyHeader) - 1u;
  while ((start < request.size()) && (request[start] == ' ')) {
    start++;
  }
  size_t const end = request.find("\r\n", start);
  if (end == std::string::npos) {
    return false;
  }

  key = request.substr(start, end - start);
  return true;
}

// Pads a message to whole blocks of kSha1BlockLength: the message, its terminator bit and its
// length in bits, which is what SHA-1 hashes.
std::string WebSocket::PadSha1Message(std::string const& message) {
  uint64_t const bits = static_cast<uint64_t>(message.size()) * 8u;
  std::string padded(message);

  // The terminator bit, the top bit of the byte behind the message.
  static constexpr char kTerminator{static_cast<char>(0x80)};
  padded.push_back(kTerminator);
  while ((padded.size() % kSha1BlockLength) != kSha1LengthPosition) {
    padded.push_back('\0');
  }
  // The length as eight bytes, the most significant first.
  for (uint_fast8_t count{8u}; count > 0u; count--) {
    padded.push_back(static_cast<char>((bits >> (8u * (count - 1u))) & 0xFFu));
  }
  return padded;
}

// Mixes one block into the state: expands it into the message schedule of 80 words and runs the
// 80 rounds over it.
void WebSocket::ProcessSha1Block(uint8_t const* block, uint32_t* state) {
  uint32_t word[kSha1Rounds];
  uint32_t a{state[0]};
  uint32_t b{state[1]};
  uint32_t c{state[2]};
  uint32_t d{state[3]};
  uint32_t e{state[4]};

  for (size_t index = 0u; index < kSha1WordsPerBlock; index++) {
    uint8_t const* chunk = &block[index * 4u];
    uint32_t value{0u};

    // The most significant byte first.
    for (uint_fast8_t byte{0u}; byte < 4u; byte++) {
      value = (value << 8u) | static_cast<uint32_t>(chunk[byte]);
    }
    word[index] = value;
  }
  // The schedule's offsets and the rounds' rotations are SHA-1's own, FIPS 180-4 6.1.2.
  // NOLINTBEGIN(readability-magic-numbers)
  for (size_t index = kSha1WordsPerBlock; index < kSha1Rounds; index++) {
    word[index] =
        RotateLeft(word[index - 3u] ^ word[index - 8u] ^ word[index - 14u] ^ word[index - 16u], 1u);
  }
  for (size_t round = 0u; round < kSha1Rounds; round++) {
    uint32_t const next = RotateLeft(a, 5u) + MixSha1(round, b, c, d) + e + word[round];
    e = d;
    d = c;
    c = RotateLeft(b, 30u);
    b = a;
    a = next;
  }
  // NOLINTEND(readability-magic-numbers)

  state[0] += a;
  state[1] += b;
  state[2] += c;
  state[3] += d;
  state[4] += e;
}
