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

#include <array>

#include "utl/bit.h"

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

std::string WebSocket::EncodeFrame(bool is_binary, std::string_view payload) {
  std::string frame;
  size_t const length{payload.size()};

  frame.push_back(static_cast<char>(is_binary ? kFinalBinaryFrame : kFinalTextFrame));
  if (length < kLength16Bit) {
    frame.push_back(static_cast<char>(length));
  } else {
    frame.push_back(static_cast<char>(kLength16Bit));
    // The high byte first; each cast keeps the low byte of what it is given.
    frame.push_back(static_cast<char>(utl::Bit<size_t>::ShiftDown(length, kByteBits)));
    frame.push_back(static_cast<char>(length));
  }
  frame.append(payload);
  return frame;
}

// A browser masks every frame it sends, each byte by one of the four of the key in turn.
void WebSocket::Unmask(std::string& payload, std::string_view key) {
  for (size_t index{0u}; index < payload.size(); index++) {
    payload[index] = static_cast<char>(utl::Bit<uint8_t>::ToggleBitGroup(
        static_cast<uint8_t>(payload[index]), static_cast<uint8_t>(key[index % kMaskLength])));
  }
}

// The extended length of a frame, in the two bytes after the header, the high byte first.
size_t WebSocket::ReadLength16Bit(std::string const& buffer) {
  return utl::Bit<size_t>::Combine(
      utl::Bit<size_t>::ShiftUp(static_cast<uint8_t>(buffer[kHeaderLength]), kByteBits),
      static_cast<uint8_t>(buffer[kHeaderLength + 1u]));
}

bool WebSocket::DecodeFrame(std::string& buffer, uint8_t& opcode, std::string& payload) {
  if (buffer.size() < kHeaderLength) {
    return false;
  }

  auto const first{static_cast<uint8_t>(buffer[0])};
  auto const second{static_cast<uint8_t>(buffer[1])};
  size_t const mask{(utl::Bit<uint8_t>::ReadBitGroup(second, kMaskFlag) != 0u) ? kMaskLength : 0u};
  size_t length{utl::Bit<uint8_t>::ReadBitGroup(second, kLengthMask)};
  size_t offset{kHeaderLength};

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
    length = ReadLength16Bit(buffer);
    offset = kHeaderLength16Bit;
  }
  if (buffer.size() < (offset + mask + length)) {
    return false;
  }

  payload.assign(buffer, offset + mask, length);
  if (mask > 0u) {
    Unmask(payload, std::string_view{&buffer[offset], kMaskLength});
  }

  opcode = utl::Bit<uint8_t>::ReadBitGroup(first, kOpcodeMask);
  buffer.erase(0u, offset + mask + length);
  return true;
}

std::string WebSocket::ConvertKeyToAcceptKey(std::string const& key) {
  std::array<uint8_t, kSha1Length> digest{};

  CalculateSha1(key + kGuid, digest);
  return ConvertToBase64(utl::span<uint8_t const>{digest.data(), digest.size()});
}

/*
 * SHA-1, here and in the header, is written as FIPS 180-4 writes it: its rounds, its schedule and
 * its padding are formulas of &, |, ^, ~ and rotations on 32-bit words, which through the bit
 * class would no longer read against the standard. Nothing promotes there, as every operand is a
 * uint32_t or a byte taken out of one.
 */
// NOLINTBEGIN(house-bitwise-in-bit-class)
void WebSocket::CalculateSha1(std::string const& message,
                              std::array<uint8_t, kSha1Length>& digest) {
  // SHA-1's initial hash value, FIPS 180-4 5.3.1.
  // NOLINTBEGIN(readability-magic-numbers)
  std::array<uint32_t, kSha1StateLength> state{
      {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u}};
  // NOLINTEND(readability-magic-numbers)
  std::string const padded = PadSha1Message(message);

  for (size_t offset{0u}; offset < padded.size(); offset += kSha1BlockLength) {
    ProcessSha1Block(std::string_view{&padded[offset], kSha1BlockLength}, state);
  }
  for (size_t word{0u}; word < kSha1StateLength; word++) {
    for (size_t octet{0u}; octet < 4u; octet++) {
      // The most significant byte first.
      digest[(word * 4u) + octet] = static_cast<uint8_t>(state[word] >> (8u * (3u - octet)));
    }
  }
}

// NOLINTEND(house-bitwise-in-bit-class)

std::string WebSocket::ConvertToBase64(utl::span<uint8_t const> bytes) {
  static constexpr char kAlphabet[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  // Three bytes of the input are four characters of six bits each, the first in the top bits.
  using GroupBits = utl::Bit<uint32_t>;
  static constexpr uint8_t kSextetBits{6u};
  static constexpr uint32_t kSextetMask{0x3Fu};
  std::string encoded;

  for (size_t offset{0u}; offset < bytes.size(); offset += 3u) {
    size_t const remaining{bytes.size() - offset};
    uint32_t group{0u};

    // The three bytes, the first in the top; a missing one is zero.
    for (uint_fast8_t index{0u}; index < 3u; index++) {
      group = GroupBits::ShiftUp(group, kByteBits);
      if (index < remaining) {
        group = GroupBits::Combine(group, bytes[offset + index]);
      }
    }

    encoded.push_back(kAlphabet[GroupBits::ReadBitGroup(group, kSextetMask, 3u * kSextetBits)]);
    encoded.push_back(kAlphabet[GroupBits::ReadBitGroup(group, kSextetMask, 2u * kSextetBits)]);
    encoded.push_back((remaining > 1u)
                          ? kAlphabet[GroupBits::ReadBitGroup(group, kSextetMask, kSextetBits)]
                          : '=');
    encoded.push_back((remaining > 2u) ? kAlphabet[GroupBits::ReadBitGroup(group, kSextetMask)]
                                       : '=');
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

  size_t const found{lowered.find(kKeyHeader)};
  if (found == std::string::npos) {
    return false;
  }

  size_t start{found + sizeof(kKeyHeader) - 1u};
  while ((start < request.size()) && (request[start] == ' ')) {
    start++;
  }
  size_t const end{request.find("\r\n", start)};
  if (end == std::string::npos) {
    return false;
  }

  key = request.substr(start, end - start);
  return true;
}

// SHA-1 again, see CalculateSha1().
// NOLINTBEGIN(house-bitwise-in-bit-class)

// Pads a message to whole blocks of kSha1BlockLength: the message, its terminator bit and its
// length in bits, which is what SHA-1 hashes.
std::string WebSocket::PadSha1Message(std::string const& message) {
  uint64_t const bits{static_cast<uint64_t>(message.size()) * 8u};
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
void WebSocket::ProcessSha1Block(std::string_view block,
                                 std::array<uint32_t, kSha1StateLength>& state) {
  std::array<uint32_t, kSha1Rounds> word{};
  uint32_t a{state[0]};
  uint32_t b{state[1]};
  uint32_t c{state[2]};
  uint32_t d{state[3]};
  uint32_t e{state[4]};

  for (size_t index{0u}; index < kSha1WordsPerBlock; index++) {
    uint32_t value{0u};

    // The most significant byte first.
    for (uint_fast8_t octet{0u}; octet < 4u; octet++) {
      value =
          (value << 8u) | static_cast<uint32_t>(static_cast<uint8_t>(block[(index * 4u) + octet]));
    }
    word[index] = value;
  }
  // The schedule's offsets and the rounds' rotations are SHA-1's own, FIPS 180-4 6.1.2.
  // NOLINTBEGIN(readability-magic-numbers)
  for (size_t index{kSha1WordsPerBlock}; index < kSha1Rounds; index++) {
    word[index] =
        RotateLeft(word[index - 3u] ^ word[index - 8u] ^ word[index - 14u] ^ word[index - 16u], 1u);
  }
  for (size_t round{0u}; round < kSha1Rounds; round++) {
    uint32_t const next{RotateLeft(a, 5u) + MixSha1(round, b, c, d) + e + word[round]};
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

// NOLINTEND(house-bitwise-in-bit-class)
