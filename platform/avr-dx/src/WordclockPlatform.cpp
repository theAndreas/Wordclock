// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Time base and console for the AVR Dx backend.
 *
 * Both halves of the console are interrupt driven, and that is not a refinement. Printing waits on
 * the wire only when the queue is full, so an answer does not stall the tick it was produced in;
 * and receiving cannot poll, because the console is read every tenth tick while the hardware holds
 * two bytes - at 115200 baud everything else typed would be lost.
 *
 * Both interrupt handlers are deliberately short, and the reason is the LED strip rather than the
 * console: the strip's own handler has to be served within the reset gap, and every handler that
 * can delay it counts against that budget. See WS2812.cpp for the timing this has to stay inside.
 */

#include "WordclockPlatform.h"

#include <avr/interrupt.h>
#include <avr/io.h>

#include "utl/array.h"
#include "utl/bit.h"

// Local to this file, so Doxygen leaves it out.
/*! \cond */
// One interrupt per millisecond. At 24 MHz the reload stays inside the counter's 16 bits,
// so the time base needs no prescaler and keeps its full resolution.
#define PLATFORM_TIMEBASE_COMPARE_VALUE static_cast<uint16_t>((F_CPU / 1000uL) - 1uL)

namespace {
// The asynchronous baud rate register counts in sixty-fourths, over the sixteen samples per bit
// the receiver takes.
constexpr uint32_t kBaudFractions{64uL};
constexpr uint32_t kSamplesPerBit{16uL};

/*
 * The asynchronous baud rate register for `baudrate`, from the data sheet. Rounded rather than
 * truncated, which keeps the error inside the receiver's tolerance at the rates the console is
 * used at.
 */
constexpr uint16_t ToBaudRegister(uint32_t baudrate) {
  return static_cast<uint16_t>(((kBaudFractions * F_CPU) + ((kSamplesPerBit / 2u) * baudrate)) /
                               (kSamplesPerBit * baudrate));
}

// Power of two, so the wrap is a mask rather than a division - these run inside the
// interrupt handlers the strip's timing budget is measured against.
static_assert(utl::Bit<uint16_t>::ReadBitGroup(PLATFORM_SERIAL_TRANSMIT_BUFFER_SIZE,
                                               PLATFORM_SERIAL_TRANSMIT_BUFFER_SIZE - 1u) == 0u,
              "WordclockPlatform: the transmit buffer size has to be a power of two");
static_assert(utl::Bit<uint16_t>::ReadBitGroup(PLATFORM_SERIAL_RECEIVE_BUFFER_SIZE,
                                               PLATFORM_SERIAL_RECEIVE_BUFFER_SIZE - 1u) == 0u,
              "WordclockPlatform: the receive buffer size has to be a power of two");

/*
 * The oscillator setting for F_CPU, so that the device runs at the clock every timing constant is
 * computed from. 0xFF for a frequency the oscillator does not offer, which the assertion below
 * turns into a build error rather than wrong pulses on the wire.
 */
constexpr uint8_t ToFrequencySelect(uint32_t frequency) {
  // The frequencies the datasheet's FRQSEL offers, each beside its setting.
  // NOLINTBEGIN(readability-magic-numbers)
  switch (frequency) {
    case 1000000uL:
      return CLKCTRL_FRQSEL_1M_gc;
    case 2000000uL:
      return CLKCTRL_FRQSEL_2M_gc;
    case 3000000uL:
      return CLKCTRL_FRQSEL_3M_gc;
    case 4000000uL:
      return CLKCTRL_FRQSEL_4M_gc;
    case 8000000uL:
      return CLKCTRL_FRQSEL_8M_gc;
    case 12000000uL:
      return CLKCTRL_FRQSEL_12M_gc;
    case 16000000uL:
      return CLKCTRL_FRQSEL_16M_gc;
    case 20000000uL:
      return CLKCTRL_FRQSEL_20M_gc;
    case 24000000uL:
      return CLKCTRL_FRQSEL_24M_gc;
    default:
      return 0xFFu;
  }
  // NOLINTEND(readability-magic-numbers)
}

constexpr uint8_t kFrequencySelect{ToFrequencySelect(F_CPU)};
static_assert(
    kFrequencySelect != 0xFFu,
    "WordclockPlatform: F_CPU has to be a frequency of the oscillator: 1, 2, 3, 4, 8, 12, 16, 20 "
    "or 24 MHz");

constexpr uint16_t kTransmitBufferMask{PLATFORM_SERIAL_TRANSMIT_BUFFER_SIZE - 1u};
constexpr uint16_t kReceiveBufferMask{PLATFORM_SERIAL_RECEIVE_BUFFER_SIZE - 1u};

utl::array<char volatile, PLATFORM_SERIAL_TRANSMIT_BUFFER_SIZE> transmit_buffer{};
uint16_t volatile transmit_head{0u};
uint16_t volatile transmit_tail{0u};
// Whether a character has been handed to the transmitter, so that flush() has one to wait for.
bool volatile transmit_started{false};

utl::array<char volatile, PLATFORM_SERIAL_RECEIVE_BUFFER_SIZE> receive_buffer{};
uint16_t volatile receive_head{0u};
uint16_t volatile receive_tail{0u};

uint32_t volatile milliseconds{0u};

}  // namespace

// The time base. Nothing but a counter, so that it can never be the handler that pushes
// the strip past its reset gap.
ISR(TCB0_INT_vect) {
  TCB0.INTFLAGS = TCB_CAPT_bm;
  milliseconds++;
}

// One character out of the queue per empty data register. Disarms itself when the queue
// runs dry, rather than firing on into an empty buffer.
ISR(USART1_DRE_vect) {
  if (transmit_head == transmit_tail) {
    utl::Bit<uint8_t>::ClearBits(PLATFORM_SERIAL_USART.CTRLA, USART_DREIE_bm);
    return;
  }

  // Cleared before every character, so that TXCIF says the last one has left the shift
  // register rather than that some character once did; flush() waits on it.
  PLATFORM_SERIAL_USART.STATUS = USART_TXCIF_bm;
  PLATFORM_SERIAL_USART.TXDATAL = static_cast<uint8_t>(transmit_buffer[transmit_tail]);
  transmit_tail = utl::Bit<uint16_t>::ReadBitGroup(static_cast<uint16_t>(transmit_tail + 1u),
                                                   kTransmitBufferMask);
  transmit_started = true;
}

/*
 * A full receive buffer drops the newest character rather than overwriting the oldest: what
 * is already queued is the beginning of a command, and keeping that lets the parser reject
 * a truncated line, while overwriting would hand it a line spliced from two.
 */
ISR(USART1_RXC_vect) {
  char const character{static_cast<char>(PLATFORM_SERIAL_USART.RXDATAL)};
  uint16_t const next_head{utl::Bit<uint16_t>::ReadBitGroup(
      static_cast<uint16_t>(receive_head + 1u), kReceiveBufferMask)};

  if (next_head != receive_tail) {
    receive_buffer[receive_head] = character;
    receive_head = next_head;
  }
}
/*! \endcond */

void InitRuntime() {
  /* avr-libc's _PROTECTED_WRITE casts its value with (uint8_t), and a value that is ours rather
   * than one of its own macros puts that cast on this line - so -Wold-style-cast reports code
   * that is not here. System.cpp's call passes RSTCTRL_SWRST_bm and is not reported. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
  _PROTECTED_WRITE(CLKCTRL.OSCHFCTRLA, kFrequencySelect);
  // No prescaler, so the peripheral clock is the oscillator and F_CPU means what the
  // pulse widths assume it means.
  _PROTECTED_WRITE(CLKCTRL.MCLKCTRLB, 0u);
#pragma GCC diagnostic pop

  TCB0.CCMP = PLATFORM_TIMEBASE_COMPARE_VALUE;
  TCB0.CTRLB = TCB_CNTMODE_INT_gc;
  TCB0.INTCTRL = TCB_CAPT_bm;
  TCB0.CTRLA = utl::Bit<uint8_t>::Combine(TCB_CLKSEL_DIV1_gc, TCB_ENABLE_bm);

  sei();
}

uint32_t millis() {
  // Four bytes read against a one-byte-wide interrupt: without the guard a tick landing
  // mid-read returns a number that was never on the clock.
  uint8_t const stored_status{SREG};
  cli();
  uint32_t const value{milliseconds};
  SREG = stored_status;

  return value;
}

/*
 * Instance methods, though some of them read no member: they are the interface the
 * firmware core calls through GetInstance(), and every backend - the simulator's
 * stand-ins included - offers it that way. Whether this backend's implementation
 * happens to need a member is its own detail, and answering the check would carry
 * that detail into the interface.
 */
// NOLINTBEGIN(readability-convert-member-functions-to-static)
void SerialPort::begin(uint32_t baudrate) {
  PLATFORM_SERIAL_PORT.DIRSET = utl::Bit<uint8_t>::ToMask(PLATFORM_SERIAL_PIN_TXD);

  PLATFORM_SERIAL_USART.BAUD = ToBaudRegister(baudrate);
  PLATFORM_SERIAL_USART.CTRLC =
      utl::Bit<uint8_t>::Combine(USART_CMODE_ASYNCHRONOUS_gc, USART_CHSIZE_8BIT_gc,
                                 USART_PMODE_DISABLED_gc, USART_SBMODE_1BIT_gc);
  PLATFORM_SERIAL_USART.CTRLA = USART_RXCIE_bm;
  PLATFORM_SERIAL_USART.CTRLB = utl::Bit<uint8_t>::Combine(USART_RXEN_bm, USART_TXEN_bm);
}

/*
 * Queues one character for the wire. Waits only when the queue is full, and then only for as long
 * as one character takes. Printing from a task must not otherwise block: the tick it runs in also
 * feeds the LED strip.
 */
void SerialPort::write(char character) {
  uint16_t const next_head{utl::Bit<uint16_t>::ReadBitGroup(
      static_cast<uint16_t>(transmit_head + 1u), kTransmitBufferMask)};

  while (next_head == transmit_tail) {
    // The handler that drains the queue may be the one being waited for, so it has to
    // be able to run - a spin with interrupts disabled here would never end.
  }

  transmit_buffer[transmit_head] = character;
  transmit_head = next_head;

  utl::Bit<uint8_t>::SetBits(PLATFORM_SERIAL_USART.CTRLA, USART_DREIE_bm);
}

void SerialPort::print(char const* text) {
  if (text == nullptr) {
    return;
  }

  // Walked to its terminator: a view of it would first have to find its length, 24 bytes of flash.
  while (*text != '\0') {
    write(*text);
    text++;  // NOLINT(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  }
}

void SerialPort::print(__FlashStringHelper const* text) {
  if (text == nullptr) {
    return;
  }

  char const* address{reinterpret_cast<char const*>(text)};

  /*
   * A string in flash, read a byte at a time at its address up to its terminator: no view reads
   * flash, and a flash_span would need the length first.
   */
  // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  for (char character{static_cast<char>(pgm_read_byte(address))}; character != '\0';
       character = static_cast<char>(pgm_read_byte(++address))) {
    write(character);
  }
  // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
}

size_t Print::print(__FlashStringHelper const* text) {
  size_t count{0u};
  if (text != nullptr) {
    char const* address{reinterpret_cast<char const*>(text)};
    // As in SerialPort::print() above.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    for (char character{static_cast<char>(pgm_read_byte(address))}; character != '\0';
         character = static_cast<char>(pgm_read_byte(++address))) {
      count += write(static_cast<uint8_t>(character));
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  }
  return count;
}

void SerialPort::PrintNumber(int32_t number) {
  // ltoa() writes the digits and their terminator before print() reads them; zeroing the buffers
  // of the two printers first cost 34 bytes of flash.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init)
  utl::array<char, kNumberStringLength> number_string;

  ltoa(number, number_string.data(), 10);
  print(number_string.data());
}

void SerialPort::PrintUnsignedNumber(uint32_t number) {
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init): as ltoa() above, ultoa() writes it.
  utl::array<char, kNumberStringLength> number_string;

  ultoa(number, number_string.data(), 10);
  print(number_string.data());
}

bool SerialPort::available() const { return receive_head != receive_tail; }

char SerialPort::read() {
  if (receive_head == receive_tail) {
    return '\0';
  }

  char const character{receive_buffer[receive_tail]};
  receive_tail = utl::Bit<uint16_t>::ReadBitGroup(static_cast<uint16_t>(receive_tail + 1u),
                                                  kReceiveBufferMask);

  return character;
}

void SerialPort::flush() {
  while (transmit_head != transmit_tail) {
    /* Waiting for the handler to empty the queue. */
  }
  // Nothing sent yet, nothing to wait for: TXCIF is 0 after reset and would never come.
  if (!transmit_started) {
    return;
  }

  while (utl::Bit<uint8_t>::ReadBitGroup(PLATFORM_SERIAL_USART.STATUS, USART_TXCIF_bm) == 0u) {
    /* And for the last character to have left the shift register. */
  }
}
// NOLINTEND(readability-convert-member-functions-to-static)
