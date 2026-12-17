// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the firmware asks of a target, on bare avr-libc: tables and text in flash and the
 *        Print and Stream that Utl prints and reads through; and the Serial its console, console.h,
 *        is bound to.
 *
 * There is no Arduino core behind it. The seam asks for a handful of types, the flash-string
 * accessors and a Serial that can print and be read, which the console of WordclockPlatform.cpp
 * prints to and reads from; all of that is a few dozen lines on avr-libc,
 * and pulling in a whole Arduino core for it would cost far more than it saves. The names are the
 * Arduino core's, as the firmware and Utl are written against them; Arduino.h beside this header
 * includes it for Utl, which includes `<Arduino.h>`.
 *
 * It also avoids the one thing that made the xmega build need a GCC plugin. The Arduino core
 * reaches Serial through Print and Stream, which are virtual, and avr-gcc puts every vtable in RAM
 * - avr-flash-vtbl exists to move them back to flash. SerialPort below declares no virtual function
 * at all, so there is no vtable to move and no plugin to keep in step with a compiler version.
 *
 * Serial is a macro rather than an object, as on the simulator, so that the singleton is
 * constructed on first use and no static initialisation order can get in front of it.
 */

#ifndef WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_WORDCLOCKPLATFORM_H_
#define WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_WORDCLOCKPLATFORM_H_

/*
 * Re-exported, every one of them: this header is the backend's Arduino API, and what includes it
 * wants - `PROGMEM` above all - is defined in them rather than here. Without the pragma an
 * include-cleaner credits those symbols to the inner header, finds nothing of this one used
 * directly, and offers to drop the include; taking that offer leaves the file resting on whatever
 * neighbour happens to include this header too.
 */
// IWYU pragma: begin_exports
#include <avr/pgmspace.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
// IWYU pragma: end_exports

/*!
 * \brief The USART of the console, USART1.
 *
 * USART1 on PC0/PC1, because USART0 drives the LED strip - see WS2812.h.
 */
#define PLATFORM_SERIAL_USART USART1
/*! \brief The port of the console's pins. */
#define PLATFORM_SERIAL_PORT PORTC
// The configuration: what a build chooses, which docs/conventions.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
#define PLATFORM_SERIAL_PIN_TXD 0u /*!< The pin of TXD, PC0. */

/*!
 * \brief The size of the transmit queue in characters, a power of two up to 128, as utl::spsc_queue
 *        holds.
 *
 * What one answer may be while the wire drains. Answers are printed from a task and must not stall
 * it, so they are queued rather than waited on; the longest the command set produces is command
 * 7's with every field at its most and an overlay text as long as a line takes, 95 characters with
 * its line end. An answer with an error in front of it per option a line got wrong is longer, some
 * 250 characters for a line of nothing else, and waits for the wire for what does not fit, some
 * 11 ms at 115200 baud: a price for a line that was wrong, where 256 would take counts of two
 * bytes, which an interrupt reads in two accesses.
 */
#define PLATFORM_SERIAL_TRANSMIT_BUFFER_SIZE 128u
/*!
 * \brief The size of the receive queue in characters, a power of two up to 128, as utl::spsc_queue
 *        holds.
 *
 * One command line, with room for the next to arrive while it is being parsed. The console is
 * polled every tenth tick, which at 115200 baud is far more than the hardware's own two bytes of
 * headroom - so the receiver has to buffer or it drops what was typed.
 */
#define PLATFORM_SERIAL_RECEIVE_BUFFER_SIZE 128u
// NOLINTEND(cppcoreguidelines-macro-usage)

/*!
 * \brief The type of a string in flash, as Arduino's.
 *
 * Only declared, never defined: it exists so that a flash string and a RAM string are different
 * types and pick different print() overloads.
 */
class __FlashStringHelper;  // NOLINT(bugprone-reserved-identifier): the Arduino core's name

/*!
 * \brief Keeps a string literal in flash, as Arduino's F().
 *
 * `PSTR()` puts the literal into flash, and the result is a `const __FlashStringHelper*`, which
 * SerialPort::print() reads from there.
 *
 * \param[in] String The string literal.
 */
// A macro as Arduino's is: PSTR() has to see the literal itself, which a function never does.
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define F(String) (reinterpret_cast<const __FlashStringHelper*>(PSTR(String)))

/*!
 * \brief Where text is printed to, as Arduino's Print: the part of it that Utl prints through.
 *
 * Utl's Error and Status print themselves to a Print, and their sources are compiled into the
 * image whether the firmware prints one or not. SerialPort is not one, so nothing here is
 * virtual at run time: the class is never made, and its table never comes into the image.
 *
 * A class that derives from it is `final`: the destructor is protected and not virtual, as no
 * Print is deleted through one, which -Wnon-virtual-dtor accepts of a final class alone. And
 * UTL_CHECK_ACCESS stays off, as Utl then reports a misuse on Serial, which is no Print here.
 */
class Print {
 public:
  /*! \brief Not copied: what derives from it is the one serial port. */
  Print(Print const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Print& operator=(Print const&) = delete;

  /*!
   * \brief Writes one byte.
   *
   * \param[in] value The byte.
   * \return The number of bytes written, 1 or 0.
   */
  virtual size_t write(uint8_t value) = 0;  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Prints a text in flash, up to its terminating null character.
   *
   * \param[in] text The text, F("...") or a PROGMEM array; nullptr prints nothing.
   * \return The number of bytes written.
   */
  size_t print(__FlashStringHelper const* text);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Prints one character.
   *
   * \param[in] character The character.
   * \return The number of bytes written, 1 or 0.
   */
  size_t print(char character) {  // NOLINT(readability-identifier-naming)
    return write(static_cast<uint8_t>(character));
  }

  /*!
   * \brief Prints `number` in decimal.
   *
   * \param[in] number The number.
   * \return The number of bytes written.
   */
  size_t print(unsigned int number);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Ends the line: a carriage return and a line feed.
   *
   * \return The number of bytes written.
   */
  size_t println() {  // NOLINT(readability-identifier-naming)
    size_t const count{write(static_cast<uint8_t>('\r'))};
    return count + write(static_cast<uint8_t>('\n'));
  }

 protected:
  Print() = default;
  ~Print() = default;
};

/*!
 * \brief Where text is read from, as Arduino's Stream: the part of it that Utl reads through.
 *
 * Utl's reader of a command line reads from a Stream, and its source is compiled into the image
 * whether the firmware reads one or not. SerialPort is not one, as it is no Print: the class is
 * never made, and its table never comes into the image. It derives from Print, as the core's does.
 */
class Stream : public Print {
 public:
  /*! \brief Not copied: what derives from it is the one serial port. */
  Stream(Stream const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Stream& operator=(Stream const&) = delete;

  /*!
   * \brief Reads one byte.
   *
   * \return The byte, or -1 when none is waiting.
   */
  virtual int read() = 0;  // NOLINT(readability-identifier-naming)

 protected:
  Stream() = default;
  ~Stream() = default;
};

/*!
 * \brief The serial port, as Arduino's Serial: the one SerialPort, on USART1.
 *
 * On Arduino, Serial is an object of the core; here it is a macro for SerialPort::GetInstance().
 */
#define Serial SerialPort::GetInstance()  // NOLINT(readability-identifier-naming)

// Below, a NOLINT keeps a name the Arduino core gives it: the firmware is written against that
// API, and these are its stand-ins.
/*!
 * \brief Brings the clock and the millisecond time base up, and enables interrupts.
 *
 * It sets the oscillator to F_CPU with no prescaler, so the peripheral clock is the oscillator,
 * and starts TCB0 as a periodic interrupt that counts millis() up once per millisecond. Has to run
 * before anything below is used, which is why main() calls it first. Arduino has no such function:
 * its core does this itself before the sketch runs.
 *
 * The oscillator is set explicitly rather than left at its reset value: the device comes up at
 * 4 MHz, and every timing constant in this backend - the baud rates, the time base, and above all
 * the strip's pulse widths - is computed from F_CPU. A mismatch between the two would not fail to
 * build, it would put wrong pulses on the wire. So the setting is derived from F_CPU, and an
 * `AVR_F_CPU` the oscillator does not offer - it offers 1, 2, 3, 4, 8, 12, 16, 20 and 24 MHz -
 * fails to build. Offering it is not enough, though: Timer.h wants a multiple of 2 MHz and
 * WS2812.cpp wants two pulse widths that still differ, which rules out 1, 2 and 3 MHz as well. 4
 * MHz is the lowest that builds.
 */
void InitRuntime();

/*!
 * \brief Returns the milliseconds since InitRuntime(), as Arduino's millis().
 *
 * Wraps after 49 days; every reader here takes a difference, which stays correct across the wrap
 * as long as it is read more often than that. The counter is read with interrupts off, which are
 * then restored to as they were.
 */
uint32_t millis();  // NOLINT(readability-identifier-naming)

/*!
 * \brief The serial console on USART1, with the functions of Arduino's Serial that the firmware
 *        calls.
 *
 * Both directions are interrupt driven. print() queues its characters and returns, and waits only
 * when the transmit queue is full, for as long as one character takes. What arrives waits in the
 * receive queue for read(); when that queue is full, the newest character is dropped.
 *
 * The overload set is the simulator's, the flash-string one that F() needs among it. byte and the
 * smaller integers reach PrintNumber() through the int overload by integral promotion, which is
 * what makes a byte print as a number here and on the simulator alike rather than as a character.
 *
 * Where it differs from Arduino's Serial: there is no Print or Stream behind it and no virtual
 * function, numbers are printed in decimal only, available() answers whether a character is
 * waiting rather than how many, and read() answers a null character rather than -1 when none is.
 *
 * \warning print() from an interrupt handler, or with interrupts off, never returns once the
 *          transmit queue is full: the handler that empties it cannot run.
 */
class SerialPort {
 private:
  static constexpr uint16_t kTransmitBufferSize{PLATFORM_SERIAL_TRANSMIT_BUFFER_SIZE};
  static constexpr uint16_t kReceiveBufferSize{PLATFORM_SERIAL_RECEIVE_BUFFER_SIZE};

  // Long enough for the widest number any overload below prints, plus sign and
  // terminator.
  static constexpr uint8_t kNumberStringLength{12u};

  constexpr SerialPort() = default;
  ~SerialPort() = default;

  /*
   * Reads no member, and is still not static: made static it cost 72 bytes of flash, as
   * GCC then compiles it and the print() overloads built on it differently. The check is
   * answered where it is defined, in Arduino.cpp.
   */
  void write(char character);  // NOLINT(readability-identifier-naming)
  void PrintNumber(int32_t number);
  void PrintUnsignedNumber(uint32_t number);

 public:
  /*! \brief Returns the one serial port, which Serial names. */
  static SerialPort& GetInstance() {
    static SerialPort singleton_instance;
    return singleton_instance;
  }

  /*! \brief Not copied: GetInstance() hands out the one there is. */
  SerialPort(SerialPort const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  SerialPort& operator=(SerialPort const&) = delete;

  /*!
   * \brief Opens the port at `baudrate`, with 8 data bits, no parity and 1 stop bit, as Arduino's
   *        begin().
   *
   * It makes TXD an output, sets the baud rate to the nearest step of the baud register, and
   * enables the transmitter, the receiver and the receive interrupt.
   *
   * \param[in] baudrate The baud rate. Nothing checks it: one too low for the 16 bits of the baud
   *                     register, below 1465 at 24 MHz, wraps.
   */
  void begin(uint32_t baudrate);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Queues a string that lives in flash, as F() makes one.
   *
   * The whole point of F(): read byte by byte out of program memory, so the literal never
   * occupies RAM. Every fixed word the command answers are built from goes through here.
   *
   * \param[in] text The string, or `nullptr`, which prints nothing.
   */
  void print(__FlashStringHelper const* text);  // NOLINT(readability-identifier-naming)
  /*!
   * \brief Queues a string in RAM, up to its terminator.
   *
   * \param[in] text The string, or `nullptr`, which prints nothing.
   */
  void print(char const* text);  // NOLINT(readability-identifier-naming)
  /*!
   * \brief Queues one character.
   *
   * \param[in] character The character.
   */
  void print(char character) { write(character); }  // NOLINT(readability-identifier-naming)
  /*!
   * \brief Queues `number` in decimal, with a minus sign if it is negative.
   *
   * \param[in] number The number.
   */
  void print(int number) { PrintNumber(number); }  // NOLINT(readability-identifier-naming)
  /*!
   * \brief Queues `number` in decimal.
   *
   * \param[in] number The number.
   */
  void print(unsigned int number) {  // NOLINT(readability-identifier-naming)
    PrintUnsignedNumber(number);
  }
  /*!
   * \brief Queues `number` in decimal, with a minus sign if it is negative.
   *
   * \param[in] number The number.
   */
  // NOLINTNEXTLINE(google-runtime-int): Arduino's Print::print(long), which the core calls
  void print(long number) {  // NOLINT(readability-identifier-naming,runtime/int)
    PrintNumber(number);
  }
  /*!
   * \brief Queues `number` in decimal.
   *
   * \param[in] number The number.
   */
  // NOLINTNEXTLINE(google-runtime-int): Arduino's Print::print(unsigned long), as above
  void print(unsigned long number) {  // NOLINT(readability-identifier-naming,runtime/int)
    PrintUnsignedNumber(number);
  }

  /*! \brief Queues the end of a line: a carriage return and a line feed. */
  void println() {  // NOLINT(readability-identifier-naming)
    write('\r');
    write('\n');
  }
  /*!
   * \brief Queues a string that lives in flash, then the end of a line.
   *
   * \param[in] text The string, or `nullptr`, which prints the end of the line alone.
   */
  void println(__FlashStringHelper const* text) {  // NOLINT(readability-identifier-naming)
    print(text);
    println();
  }
  /*!
   * \brief Queues a string in RAM, then the end of a line.
   *
   * \param[in] text The string, or `nullptr`, which prints the end of the line alone.
   */
  void println(char const* text) {  // NOLINT(readability-identifier-naming)
    print(text);
    println();
  }
  /*!
   * \brief Queues `number` in decimal, then the end of a line.
   *
   * \param[in] number The number.
   */
  void println(int number) {  // NOLINT(readability-identifier-naming)
    print(number);
    println();
  }

  /*! \brief Returns whether a received character is waiting to be read. */
  [[nodiscard]] bool available() const;  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Takes the next character out of the receive queue.
   *
   * \return The character, or a null character when there is nothing queued. That is what the
   *         core's reader treats as "nothing there" - it asks available() first, so this only has
   *         to be defined, not meaningful.
   */
  char read();  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Waits until the queue has reached the wire.
   *
   * Only for the paths that are about to stop the processor - a restart otherwise cuts its own
   * answer off mid-sentence. It waits for the queue to empty, then for the USART's transmit
   * complete flag `TXCIF`, which the transmit handler clears before every character, so that it
   * is set once the last one has left the shift register. With nothing sent yet, it returns at
   * once.
   *
   */
  void flush();  // NOLINT(readability-identifier-naming)
};

#endif  // WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_WORDCLOCKPLATFORM_H_
