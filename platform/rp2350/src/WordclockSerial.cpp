// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The port Serial is bound to: the core's serial port plus an injected line source.
 */

#include "Arduino.h"

#ifndef WORDCLOCK_ARDUINO_SHIM
#error \
    "WordclockSerial: the core's Arduino.h was included instead of this platform's. Put platform/rp2350/include ahead of the framework on the include path, or the web console will be silently mute."  // NOLINT(whitespace/line_length)
#endif

#include <limits>

#include "Communication/console.h"
#include "CommunicationError.h"
#include "utl/array.h"
#include "utl/charconv.h"
#include "utl/optional.h"
#include "utl/result.h"
#include "utl/spsc_queue.h"
#include "utl/status.h"
#include "utl/string_view.h"

namespace {
/*
 * The characters injected and not read yet. Here rather than a member, as the header would have
 * to include utl/spsc_queue.h, whose errors include Arduino.h and so the header itself.
 *
 * One producer - the web socket's event handler - and one consumer, the firmware's tick, on one
 * core, which is what utl::spsc_queue is for: the handler runs from lwIP's callbacks, which
 * arduino-pico runs in the CYW43's async context - its low-priority interrupt, or nested in a call
 * of loop()'s into lwIP as it lets the context go - and that context belongs to the core that set
 * it up. initVariant() sets it up on core 0 before setup(), and loop()
 * runs on core 0 too, as this firmware has no setup1() or loop1() to start core 1. A loop1() that
 * reads Serial, or a second injecting context, would break that and need a lock here.
 */
utl::spsc_queue<char, WORDCLOCK_SERIAL_INJECT_BUFFER_SIZE> injected;

static_assert(decltype(injected)::capacity() == WordclockSerial::GetInjectCapacity(),
              "WordclockSerial: the capacity it reports is the queue's");
}  // namespace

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

utl::Status WordclockSerial::Inject(utl::string_view text) {
  if (text.empty()) {
    return CommunicationError::kNoCharacters;
  }

  /*
   * All of it or none: a part taken without the end of its command would be read together with
   * the command after it. The reader only ever frees room, so the room measured here is there to
   * the end, and no push below can find the queue full.
   */
  if (text.size() > (GetInjectCapacity() - injected.size())) {
    return CommunicationError::kBufferFull;
  }

  for (char const character : text) {
    static_cast<void>(injected.push(character));
  }

  return utl::Status::Ok();
}

int WordclockSerial::available() const {
  int const from_port{wordclock_platform::HardwarePort().available()};

  if (from_port > 0) {
    return from_port;
  }

  return injected.empty() ? 0 : 1;
}

int WordclockSerial::read() {
  Stream& port{wordclock_platform::HardwarePort()};

  if (port.available() > 0) {
    return port.read();
  }
  utl::optional<char> const character{injected.pop()};
  if (character) {
    return static_cast<unsigned char>(*character);
  }

  return -1;
}

void WordclockSerial::print(char const* text) {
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
  if (character == '\n') {
    println();
    return;
  }

  wordclock_platform::HardwarePort().write(static_cast<uint8_t>(character));
  AppendToLine(character);
}

void WordclockSerial::println() {
  wordclock_platform::HardwarePort().write(static_cast<uint8_t>('\r'));
  wordclock_platform::HardwarePort().write(static_cast<uint8_t>('\n'));

  FlushLine();
}

void WordclockSerial::println(char const* text) {
  print(text);
  println();
}

void WordclockSerial::println(int number) {
  print(number);
  println();
}

void WordclockSerial::println(__FlashStringHelper const* text) {
  print(text);
  println();
}

void WordclockSerial::flush() { wordclock_platform::HardwarePort().flush(); }
// NOLINTEND(readability-convert-member-functions-to-static)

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
