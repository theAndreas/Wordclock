// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Where the settings survive a restart, in the on-chip EEPROM, see Storage.h.
 */

#include "Storage.h"

#include <avr/eeprom.h>
#include <avr/io.h>

#include "StorageError.h"
#include "WordclockPlatform.h"

namespace {
/* The length byte, and the blob behind it. */
constexpr uint16_t kLengthAddress{STORAGE_EEPROM_ADDRESS};
constexpr uint16_t kDataAddress{STORAGE_EEPROM_ADDRESS + 1u};

// The part's EEPROM has to hold both, or a write would run off its end and silently do
// nothing.
static_assert((STORAGE_EEPROM_ADDRESS + 1u + STORAGE_CAPACITY) <= EEPROM_SIZE,
              "Storage: the capacity does not fit in this device's EEPROM");

// avr-libc's EEPROM functions take the offset into the EEPROM in a pointer's clothes; it
// never points at RAM and is never dereferenced as such, so the cast is the interface.
// NOLINTNEXTLINE(performance-no-int-to-ptr)
uint8_t* ToEepromAddress(uint16_t offset) { return reinterpret_cast<uint8_t*>(offset); }

}  // namespace

/*
 * Instance methods, though some of them read no member: they are the interface the
 * firmware core calls through GetInstance(), and every backend - the simulator's
 * stand-ins included - offers it that way. Whether this backend's implementation
 * happens to need a member is its own detail, and answering the check would carry
 * that detail into the interface.
 */
// NOLINTBEGIN(readability-convert-member-functions-to-static)
utl::Status Storage::Read(utl::span<utl::byte> blob) const {
  if (blob.empty() || (blob.size() > kCapacity)) {
    return StorageError::kInvalidBlob;
  }

  uint8_t const stored_length{eeprom_read_byte(ToEepromAddress(kLengthAddress))};

  if (stored_length != static_cast<uint8_t>(blob.size())) {
    return StorageError::kNotFound;
  }

  eeprom_read_block(blob.data(), ToEepromAddress(kDataAddress), blob.size());

  return utl::Status::Ok();
}

utl::Status Storage::Write(utl::span<utl::byte const> blob) {
  if (blob.empty() || (blob.size() > kCapacity)) {
    return StorageError::kInvalidBlob;
  }

  // update rather than write: it leaves bytes that already match untouched, and the
  // settings are saved on every change.
  eeprom_update_block(blob.data(), ToEepromAddress(kDataAddress), blob.size());
  eeprom_update_byte(ToEepromAddress(kLengthAddress), static_cast<uint8_t>(blob.size()));

  return utl::Status::Ok();
}

utl::Status Storage::Clear() {
  eeprom_update_byte(ToEepromAddress(kLengthAddress), kLengthEmpty);

  return utl::Status::Ok();
}
// NOLINTEND(readability-convert-member-functions-to-static)
