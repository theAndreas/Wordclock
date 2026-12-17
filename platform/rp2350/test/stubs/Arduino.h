// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * Stand-in for the arduino-pico core, enough of it to compile and link the backend on the
 * host. Serial here is the *hardware* port: platform/rp2350/include/Arduino.h shadows this
 * file, captures this object, and rebinds Serial to WordclockSerial.
 */
#ifndef WORDCLOCK_PLATFORM_RP2350_TEST_STUBS_ARDUINO_H_
#define WORDCLOCK_PLATFORM_RP2350_TEST_STUBS_ARDUINO_H_
/* Under the framework's names, because it stands in for the framework's header. */
// NOLINTBEGIN(readability-identifier-naming)
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

typedef uint8_t byte;

#include "avr/pgmspace.h"  // IWYU pragma: export
#define F(x) reinterpret_cast<const __FlashStringHelper*>(x)

/* The Pico's default I2C0 pins, which is what the drivers ask for by name. */
#define SDA 4
#define SCL 5

/* Where the core puts it, see WordclockSerial.h - a global one would be a second class. */
namespace arduino {
class __FlashStringHelper;
}
using arduino::__FlashStringHelper;

/*
 * The core's Print, the part Utl prints its errors and the answers to commands through: its
 * sources are compiled into the suite as into the image. In namespace arduino as the core's, and
 * Stream derives from it.
 */
namespace arduino {
class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t) = 0;
  size_t print(__FlashStringHelper const* text) {
    size_t count{0};
    for (char const* c{reinterpret_cast<char const*>(text)}; c != nullptr && *c != '\0'; ++c) {
      count += write(static_cast<uint8_t>(*c));
    }
    return count;
  }
  size_t print(char c) { return write(static_cast<uint8_t>(c)); }
  size_t print(unsigned int number) {
    size_t count{0};
    for (char const digit : std::to_string(number)) {
      count += write(static_cast<uint8_t>(digit));
    }
    return count;
  }
  size_t println() {
    size_t const count{print('\r')};
    return count + print('\n');
  }
};
}  // namespace arduino
using arduino::Print;

/* The test drives Incoming and inspects Written. */
struct Stream : Print {
  std::string Incoming;
  std::string Written;
  void begin(unsigned long) {}  // NOLINT(runtime/int)
  int available() { return static_cast<int>(Incoming.size()); }
  int read() {
    if (Incoming.empty()) return -1;
    int c = static_cast<unsigned char>(Incoming[0]);
    Incoming.erase(0, 1);
    return c;
  }
  size_t write(uint8_t b) override {
    Written.push_back(static_cast<char>(b));
    return 1;
  }
  void flush() {}
};

/*
 * What the backend asks the chip itself for. Named after the part on this core, where the
 * ESP32's is named ESP. Recorded rather than only linkable since the update path exists: what
 * a case there has to tell apart is a restart *asked for* from one taken inside the handler,
 * and the second one would have sent the browser nothing.
 */
struct Rp2040Class {
  bool Restarted{false};

  uint32_t getFreeHeap() { return 0u; }
  void restart() { Restarted = true; }
};
extern Rp2040Class rp2040;

/* Milliseconds since the start, which the test advances itself rather than measuring. */
extern unsigned long TestMillis;  // NOLINT(runtime/int)
unsigned long millis();           // NOLINT(runtime/int)
extern Stream Serial;
// NOLINTEND(readability-identifier-naming)
#endif  // WORDCLOCK_PLATFORM_RP2350_TEST_STUBS_ARDUINO_H_
