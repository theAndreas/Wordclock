// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The I2C bus the clock chip and the light sensor share, see Twi.h.
 */

#include "Twi.h"

#include <avr/io.h>

#include "TwiError.h"
#include "utl/array.h"
#include "utl/bit.h"

namespace {

// The two bits of MSTATUS that end a transfer for good, as one byte: the vendor's masks are
// int, and ORing them gives an int again.
constexpr uint8_t kBusFailure{TWI_ARBLOST_bm | TWI_BUSERR_bm};

// The data sheet's baud formula without the rise-time term, which is negligible against
// the pull-ups this bus is built with. The five is the controller's own overhead per bit.
constexpr uint32_t kBaudOverheadCycles{5uL};
constexpr uint32_t kBaudCycles{(F_CPU / (2uL * TWI_FREQUENCY_HZ)) - kBaudOverheadCycles};
constexpr uint8_t kBaudRegister{static_cast<uint8_t>(kBaudCycles)};

/*
 * How long one byte may take before the bus is given up on, in bit times. In bit times so that
 * it means a duration rather than a number of spins: twenty of them is twice what a byte needs,
 * which leaves room for a device stretching the clock and still keeps a dead bus far inside a
 * single tick.
 */
constexpr uint32_t kTimeoutBitTimes{20u};
/*
 * The processor cycles one poll of the status is taken to cost, which turns the bit times into
 * polls: a volatile register read, a mask and a branch, call it eight cycles. Guessing low is the
 * safe direction: it yields more iterations, so an inaccurate estimate lengthens the timeout
 * rather than cutting a healthy transfer short.
 */
constexpr uint32_t kTimeoutLoopCycles{8u};
// The polls of the status a wait for one byte makes before it gives up.
constexpr uint16_t kTimeoutLoops{
    static_cast<uint16_t>(((F_CPU / TWI_FREQUENCY_HZ) * kTimeoutBitTimes) / kTimeoutLoopCycles)};

}  // namespace

// Local to this file, so Doxygen leaves it out.
/*! \cond */
/* The bus the strip left free, see Twi.h. */
#define TWI_PERIPHERAL TWI1
/*! \endcond */

/*
 * Both figures below are derived from F_CPU, and both fail quietly rather than loudly if it
 * is changed far enough: a baud register computed from too low a clock underflows to a huge
 * value and drops the bus to a crawl, and a timeout rounded to zero makes every transfer
 * report failure without ever waiting. Neither shows up as a build error on its own.
 */
static_assert((F_CPU / (2uL * TWI_FREQUENCY_HZ)) > kBaudOverheadCycles,
              "Twi: F_CPU is too low for this bus frequency, the baud register would underflow");
static_assert(kBaudCycles <= 0xFFu,
              "Twi: F_CPU is too high for this bus frequency, the baud register does not fit");
static_assert(kTimeoutLoops > 0u,
              "Twi: the timeout rounded down to zero, every transfer would fail immediately");

/*
 * Waits for a written byte to have been acknowledged: kNoAcknowledge when the device did not
 * answer, kTimeout when the bus never reported the byte as sent at all.
 */
utl::Status Twi::WaitForWrite() {
  for (uint_fast16_t loops{kTimeoutLoops}; loops > 0u; loops--) {
    uint8_t const status{TWI_PERIPHERAL.MSTATUS};

    if (utl::Bit<uint8_t>::ReadBitGroup(status, kBusFailure) != 0u) {
      return TwiError::kBusError;
    }

    if (utl::Bit<uint8_t>::ReadBitGroup(status, TWI_WIF_bm) != 0u) {
      // Written, but not necessarily to anybody: an unfitted device leaves the line
      // high, which reads back as a missing acknowledge.
      if (utl::Bit<uint8_t>::ReadBitGroup(status, TWI_RXACK_bm) != 0u) {
        return TwiError::kNoAcknowledge;
      }
      return utl::Status::Ok();
    }
  }

  return TwiError::kTimeout;
}

utl::Status Twi::WaitForRead() {
  for (uint_fast16_t loops{kTimeoutLoops}; loops > 0u; loops--) {
    uint8_t const status{TWI_PERIPHERAL.MSTATUS};

    if (utl::Bit<uint8_t>::ReadBitGroup(status, kBusFailure) != 0u) {
      return TwiError::kBusError;
    }
    if (utl::Bit<uint8_t>::ReadBitGroup(status, TWI_RIF_bm) != 0u) {
      return utl::Status::Ok();
    }
  }

  return TwiError::kTimeout;
}

/*
 * Releases the bus. Sent on every path out of a transfer, the failing ones included: a transfer
 * abandoned without a stop leaves the bus owned, and the next reader - the other chip on it -
 * would find it busy for good.
 */
void Twi::Stop() { TWI_PERIPHERAL.MCTRLB = TWI_MCMD_STOP_gc; }

void Twi::Init() {
  if (initialised_) {
    return;
  }

  TWI_PERIPHERAL.MBAUD = kBaudRegister;
  TWI_PERIPHERAL.MCTRLA = TWI_ENABLE_bm;
  // The controller comes up believing the bus state unknown, and refuses to start a
  // transfer until it is told otherwise.
  TWI_PERIPHERAL.MSTATUS = TWI_BUSSTATE_IDLE_gc;

  initialised_ = true;
}

// Not const, though nothing here writes a member: these drive the hardware, and a
// const would say they change nothing.
// NOLINTBEGIN(readability-make-member-function-const)
utl::Status Twi::Write(uint8_t address, utl::span<utl::byte const> data) {
  if (!initialised_) {
    return TwiError::kNotInitialised;
  }

  TWI_PERIPHERAL.MADDR = utl::Bit<uint8_t>::ShiftUp(address, 1u);

  utl::Status status{WaitForWrite()};
  for (uint_fast8_t index{0u}; status.IsOk() && (index < data.size()); index++) {
    TWI_PERIPHERAL.MDATA = utl::to_integer<uint8_t>(data[index]);
    status = WaitForWrite();
  }

  Stop();
  return status;
}

utl::Status Twi::Read(uint8_t address, utl::span<utl::byte> data) {
  if (!initialised_) {
    return TwiError::kNotInitialised;
  }
  if (data.empty()) {
    return TwiError::kNothingToRead;
  }
  // A byte, as the bus's transfers are never longer: compared in eight bits rather than sixteen.
  auto const length{static_cast<uint8_t>(data.size())};

  TWI_PERIPHERAL.MADDR = utl::Bit<uint8_t>::SetBit(utl::Bit<uint8_t>::ShiftUp(address, 1u), 0u);

  for (uint_fast8_t index{0u}; index < length; index++) {
    utl::Status const status{WaitForRead()};
    if (!status.IsOk()) {
      Stop();
      return status;
    }

    data[index] = static_cast<utl::byte>(TWI_PERIPHERAL.MDATA);

    if (index < (length - 1u)) {
      TWI_PERIPHERAL.MCTRLB = TWI_MCMD_RECVTRANS_gc;
    }
  }

  TWI_PERIPHERAL.MCTRLB = utl::Bit<uint8_t>::Combine(TWI_ACKACT_NACK_gc, TWI_MCMD_STOP_gc);
  return utl::Status::Ok();
}
// NOLINTEND(readability-make-member-function-const)

// The device before its register, as every I2C library of Arduino's orders them.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
utl::Status Twi::WriteRegister(uint8_t address, uint8_t register_address, utl::byte value) {
  utl::array<utl::byte, 2u> const buffer{{static_cast<utl::byte>(register_address), value}};

  return Write(address, buffer);
}

// The device before its register, as WriteRegister() has them.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
utl::Status Twi::ReadRegister(uint8_t address, uint8_t register_address,
                              utl::span<utl::byte> data) {
  auto const pointer{static_cast<utl::byte>(register_address)};
  return Write(address, utl::span<utl::byte const>{&pointer, 1u}).AndThen([&] {
    return Read(address, data);
  });
}
