// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The I2C bus the clock chip and the light sensor share.
 *
 * A host-only master, polled rather than interrupt driven: both devices on it are read at most once
 * a second, and a transfer of a few bytes at 100 kHz is far shorter than the tick it happens in.
 *
 * Every wait is bounded. A sensor that is not fitted, or a bus held low by one that has locked up,
 * must cost a return code and not the clock - the display and the console have to keep working on a
 * board where neither chip is populated.
 *
 * TWI1 rather than TWI0, and that is not free choice: TWI0 can only reach PA2 and PA3, which carry
 * the LED strip's clock and its data line. TWI1's default pins are untouched by anything else here.
 */

#ifndef WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_TWI_H_
#define WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_TWI_H_

#include <stdint.h>

#include "utl/byte.h"
#include "utl/span.h"
#include "utl/status.h"

// The configuration: what a build chooses, which docs/conventions.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
/*! \brief The clock of the bus, in hertz. */
#define TWI_FREQUENCY_HZ 100000uL
// NOLINTEND(cppcoreguidelines-macro-usage)

/*!
 * \brief The host of the two-wire bus on TWI1, which the clock chip and the light sensor share.
 *
 * There is one instance, GetInstance(), and Init() brings it up. A transfer polls the status for
 * each byte for at most a few bit times, and gives up on an arbitration lost, a bus error or
 * a written byte that is not acknowledged. Every transfer that has addressed a device ends with a
 * stop condition, the failing ones included, so the bus is free for the next one.
 */
class Twi {
 private:
  bool initialised_{false};

  constexpr Twi() = default;
  ~Twi() = default;

  static utl::Status WaitForWrite();
  static utl::Status WaitForRead();
  static void Stop();

 public:
  /*! \brief Returns the one bus. */
  static Twi& GetInstance() {
    static Twi singleton_instance;
    return singleton_instance;
  }

  /*! \brief Not copied: GetInstance() hands out the one there is. */
  Twi(Twi const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Twi& operator=(Twi const&) = delete;

  /*!
   * \brief Brings the bus up: its baud rate for TWI_FREQUENCY_HZ, the host enabled and the bus
   *        state set to idle.
   *
   * Only the first call acts; the ones after it return at once.
   */
  void Init();

  /*!
   * \brief Writes `length` bytes to a device.
   *
   * With a `length` of 0, it only addresses the device and stops, which tells whether the device
   * answers.
   *
   * \param[in] address The address of the device in seven-bit form, as it is printed in the data
   *                    sheets; the read/write bit is added here.
   * \param[in] data The bytes to write, at most 255.
   * \return Ok, or TwiError::kNotInitialised before Init(), which leaves the bus untouched. Or
   *         TwiError::kNoAcknowledge if the device does not acknowledge its address or a byte,
   *         TwiError::kBusError if the arbitration is lost or the bus reports an error, or
   *         TwiError::kTimeout if a byte is not reported as sent in time; the transfer is then
   *         stopped there, and the bytes before that one have reached the device.
   */
  utl::Status Write(uint8_t address, utl::span<utl::byte const> data);

  /*!
   * \brief Reads as many bytes from a device as `data` holds.
   *
   * Every byte but the last is acknowledged, the last one is not: that is how the device is told
   * to stop driving the bus, and acknowledging it too would leave it sending into the stop
   * condition.
   *
   * \param[in] address The address of the device in seven-bit form, as it is printed in the data
   *                    sheets; the read/write bit is added here.
   * \param[out] data Where the bytes go, at most 255.
   * \return Ok, or TwiError::kNotInitialised before Init() or TwiError::kNothingToRead with an
   *         empty `data`, which leave the bus untouched and `data` as it was. Or TwiError::kTimeout
   *         if a byte does not arrive in time, which is also what a device that does not
   *         acknowledge its address leads to, or TwiError::kBusError if the arbitration is lost or
   *         the bus reports an error; the transfer is then stopped there, `data` holds the bytes
   *         that arrived before, and the rest of it is left as it was.
   */
  utl::Status Read(uint8_t address, utl::span<utl::byte> data);

  /*!
   * \brief Writes `value` into the register `register_address` of a device.
   *
   * One register write, the shape every configuration command on this bus takes: the register
   * address and the value, in one Write().
   *
   * \param[in] address The address of the device in seven-bit form.
   * \param[in] register_address The register.
   * \param[in] value The value.
   * \return Ok, or an error of Write().
   */
  utl::Status WriteRegister(uint8_t address, uint8_t register_address, utl::byte value);

  /*!
   * \brief Points a device at a register and reads as many bytes from there as `data` holds, which
   *        is how both chips are read.
   *
   * Two transfers rather than a repeated start: the pointer write is stopped before the read
   * begins. Both chips here keep their register pointer across the stop, and separating the
   * transfers keeps this simple enough to have no second waiting path to get wrong.
   *
   * \param[in] address The address of the device in seven-bit form.
   * \param[in] register_address The register to start at.
   * \param[out] data Where the bytes go, at least 1 and at most 255.
   * \return Ok, or an error of Write() for the pointer write, which leaves `data` as it was, or one
   *         of Read().
   */
  utl::Status ReadRegister(uint8_t address, uint8_t register_address, utl::span<utl::byte> data);
};

#endif  // WORDCLOCK_PLATFORM_AVR_DX_INCLUDE_TWI_H_
