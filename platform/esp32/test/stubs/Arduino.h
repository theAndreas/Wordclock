// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * Stand-in for the ESP32 Arduino core, enough of it to compile and link the backend on
 * the host. Serial here is the *hardware* port: platform/esp32/include/Arduino.h shadows
 * this file, captures this object, and rebinds Serial to WordclockSerial.
 */
#ifndef WORDCLOCK_PLATFORM_ESP32_TEST_STUBS_ARDUINO_H_
#define WORDCLOCK_PLATFORM_ESP32_TEST_STUBS_ARDUINO_H_
/* Under the framework's names, because it stands in for the framework's header. */
// NOLINTBEGIN(readability-identifier-naming)
#include <pgmspace.h>  // IWYU pragma: export
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>
typedef uint8_t byte;
#define F(x) reinterpret_cast<const __FlashStringHelper*>(x)
#define SDA 8
#define SCL 9
/*
 * Enough of the core's digital IO for the supply switch to link. The test never reads a pin
 * back, so what a write did is not recorded: the switch's own state is kept in PowerSwitch and
 * that is what a case would ask.
 */
#define OUTPUT 1
#define HIGH 1
#define LOW 0
void pinMode(uint8_t, uint8_t);
void digitalWrite(uint8_t, uint8_t);
class __FlashStringHelper;
void configTzTime(char const*, char const*, char const* = nullptr);

/*
 * The core's Print, the part Utl prints its errors and the answers to commands through: its
 * sources are compiled into the suite as into the image. Stream derives from it, as the core's
 * does.
 */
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
 * What the backend asks the chip itself for. restart() records rather than restarts: a
 * finished firmware update ends in one, and the case for it wants to see that the reboot was
 * asked for on the tick after the answer went out - which is the whole of why the restart is
 * deferred and not done in the handler.
 */
struct EspClass {
  bool Restarted{false};
  uint32_t getFreeHeap() { return 0u; }
  void restart() { Restarted = true; }
};
extern EspClass ESP;

/* Milliseconds since the start, which the test advances itself rather than measuring. */
extern unsigned long TestMillis;  // NOLINT(runtime/int)
unsigned long millis();           // NOLINT(runtime/int)
extern Stream Serial;
// NOLINTEND(readability-identifier-naming)
#endif  // WORDCLOCK_PLATFORM_ESP32_TEST_STUBS_ARDUINO_H_
