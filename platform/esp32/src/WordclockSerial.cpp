// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The port Serial is bound to: the UART plus an injected line source.
 */

#include "Arduino.h"

#ifndef WORDCLOCK_ARDUINO_SHIM
#error \
    "WordclockSerial: the core's Arduino.h was included instead of this platform's. Put platform/esp32/include ahead of the framework on the include path, or the web console will be silently mute."  // NOLINT(whitespace/line_length)
#endif

#include <limits>

#include "Communication/console.h"
#include "CommunicationError.h"
#include "utl/array.h"
#include "utl/charconv.h"
#include "utl/optional.h"
#include "utl/result.h"
#include "utl/status.h"
#include "utl/string_view.h"

/*
 * Instance methods, though some of them read no member: they are the interface the
 * firmware core calls through GetInstance(), and every backend - the simulator's
 * stand-ins included - offers it that way. Whether this backend's implementation
 * happens to need a member is its own detail, and answering the check would carry
 * that detail into the interface.
 */
// NOLINTBEGIN(readability-convert-member-functions-to-static)
// NOLINTNEXTLINE(google-runtime-int): the type of Arduino's begin(), as in the header
void WordclockSerial::begin(unsigned long baud_rate) {  // NOLINT(runtime/int)
  wordclock_platform::HardwarePortBegin(baud_rate);
}

// Written by the producer only, which is what keeps this free of a lock - see the note on
// the indices in the header.
utl::Status WordclockSerial::Inject(utl::string_view text) {
  if (text.empty()) {
    return CommunicationError::kNoCharacters;
  }

  size_t head{inject_head_.load(std::memory_order_relaxed)};
  size_t const tail{inject_tail_.load(std::memory_order_acquire)};
  size_t const waiting{utl::Bit<size_t>::ReadBitGroup(head - tail, kInjectBufferSize - 1u)};

  /*
   * All of it or none: a part taken without the end of its command would be read together with
   * the command after it. One slot stays empty, which is what tells a full buffer from an empty
   * one. The reader only ever frees slots, so the room measured here is there to the end.
   */
  if (text.size() > (kInjectBufferSize - 1u - waiting)) {
    return CommunicationError::kBufferFull;
  }

  for (char const character : text) {
    inject_buffer_[head] = character;
    head = NextIndex(head);
  }
  // Published after the characters, so the reader cannot see the index move ahead of the data
  // it points at.
  inject_head_.store(head, std::memory_order_release);

  return utl::Status::Ok();
}

int WordclockSerial::available() const {
  int const from_port{wordclock_platform::HardwarePort().available()};

  if (from_port > 0) {
    return from_port;
  }

  return IsInjectEmpty() ? 0 : 1;
}

int WordclockSerial::read() {
  Stream& port{wordclock_platform::HardwarePort()};

  if (port.available() > 0) {
    return port.read();
  }
  if (!IsInjectEmpty()) {
    return static_cast<unsigned char>(ReadInjected());
  }

  return -1;
}

void WordclockSerial::print(char const* text) {
  std::scoped_lock const lock(output_mutex_);
  if (text == nullptr) {
    return;
  }

  for (char const character : utl::string_view{text}) {
    print(character);
  }
}

void WordclockSerial::print(__FlashStringHelper const* text) {
  // On this target flash is read through the same address space, so what F() wrapped can
  // be read as an ordinary string.
  print(reinterpret_cast<char const*>(text));
}

void WordclockSerial::print(int number) {
  std::scoped_lock const lock(output_mutex_);
  // The most digits an int has, its sign and the terminator, which to_chars() leaves to the
  // initialisation.
  static constexpr size_t kDigitsCapacity{std::numeric_limits<int>::digits10 + 3u};
  utl::array<char, kDigitsCapacity> digits{};

  // Cannot fail, as the buffer holds the longest an int is; nothing goes out if it did.
  utl::Result<char*> const written{
      utl::to_chars(digits.data(), &digits[kDigitsCapacity - 1u], number)};
  if (written.IsOk()) {
    print(digits.data());
  }
}

void WordclockSerial::print(char character) {
  std::scoped_lock const lock(output_mutex_);
  if (character == '\n') {
    println();
    return;
  }

  wordclock_platform::HardwarePort().write(static_cast<uint8_t>(character));
  AppendToLine(character);
}

void WordclockSerial::println() {
  std::scoped_lock const lock(output_mutex_);
  wordclock_platform::HardwarePort().write(static_cast<uint8_t>('\r'));
  wordclock_platform::HardwarePort().write(static_cast<uint8_t>('\n'));

  FlushLine();
}

void WordclockSerial::println(char const* text) {
  std::scoped_lock const lock(output_mutex_);
  print(text);
  println();
}

void WordclockSerial::println(int number) {
  std::scoped_lock const lock(output_mutex_);
  print(number);
  println();
}

void WordclockSerial::println(__FlashStringHelper const* text) {
  std::scoped_lock const lock(output_mutex_);
  print(text);
  println();
}

void WordclockSerial::flush() { wordclock_platform::HardwarePort().flush(); }
// NOLINTEND(readability-convert-member-functions-to-static)

char WordclockSerial::ReadInjected() {
  size_t const tail{inject_tail_.load(std::memory_order_relaxed)};
  char const character{inject_buffer_[tail]};

  // Published after the character was taken, so the producer cannot refill the slot
  // while it is still being read.
  inject_tail_.store(NextIndex(tail), std::memory_order_release);

  return character;
}

/*
 * Collects the line the sink will be handed. A line that outgrows the buffer is flushed early
 * rather than cut: the client then sees the answer split over two frames, which is readable,
 * where a truncated line would silently lose its end.
 */
void WordclockSerial::AppendToLine(char character) {
  if (line_used_ >= (kLineLength - 1u)) {
    FlushLine();
  }

  line_buffer_[line_used_++] = character;
}

/*
 * Hands the collected line to whoever registered for it. An empty line is dropped, because
 * println() is also used to terminate output that print() already ended with a newline -
 * passing that on would send a blank frame after every answer.
 */
void WordclockSerial::FlushLine() {
  if (line_used_ == 0u) {
    return;
  }

  line_buffer_[line_used_] = '\0';
  line_used_ = 0u;

  if (line_sink_ != nullptr) {
    line_sink_(line_buffer_.data());
  }
}

// The console of console.h, bound to this port: the serial port and the web socket.
namespace console {

utl::optional<char> Read() {
  if (Serial.available() <= 0) {
    return utl::nullopt;
  }
  return static_cast<char>(Serial.read());
}

void Print(char character) { Serial.print(character); }

void Print(char const* text) { Serial.print(text); }

void Print(__FlashStringHelper const* text) { Serial.print(text); }

void Print(int number) { Serial.print(number); }

// An int holds every uint16_t here, and the port prints no unsigned int.
static_assert(sizeof(int) > sizeof(uint16_t), "Console: an int holds a uint16_t");
void Print(uint16_t number) { Serial.print(static_cast<int>(number)); }

void PrintLine() { Serial.println(); }

}  // namespace console
