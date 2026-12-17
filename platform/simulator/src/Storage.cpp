// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Simulator implementation of the settings store, backed by a file.
 */

#include "sim/Storage.h"

// Google keeps it out of production code; the simulator is not, and std::remove() of <cstdio>
// is banned.
#include <filesystem>  // NOLINT(build/c++17)
#include <fstream>
#include <ios>
#include <system_error>

#include "StorageError.h"

/*
 * Not static, though nothing in them reads a member: these stand in for the backends the
 * clock really runs on, and there the same call reaches a peripheral through instance
 * state. A stand-in that answered the check would have a different API from the thing it
 * stands in for, which is the one property it exists to keep.
 */
// NOLINTBEGIN(readability-convert-member-functions-to-static)
utl::Status Storage::Read(utl::span<utl::byte> blob) const {
  if (blob.empty() || (blob.size() > kCapacity)) {
    return StorageError::kInvalidBlob;
  }

  std::ifstream file{STORAGE_FILE_NAME, std::ios::binary};
  if (!file) {
    return StorageError::kNotFound;
  }

  auto const wanted{static_cast<std::streamsize>(blob.size())};
  file.read(reinterpret_cast<char*>(blob.data()), wanted);
  bool const is_whole{file.gcount() == wanted};
  /*
   * One byte more would mean the file outgrew what is being asked for, which is the
   * same mismatch as one byte less. Only asked when the read delivered, because a failed
   * one leaves the stream refusing every read after it.
   */
  bool const is_at_end{is_whole && (file.peek() == std::ifstream::traits_type::eof())};

  if (!is_whole || !is_at_end) {
    return StorageError::kNotFound;
  }

  return utl::Status::Ok();
}

utl::Status Storage::Write(utl::span<utl::byte const> blob) {
  if (blob.empty() || (blob.size() > kCapacity)) {
    return StorageError::kInvalidBlob;
  }

  std::ofstream file{STORAGE_FILE_NAME, std::ios::binary | std::ios::trunc};
  if (!file) {
    return StorageError::kUnavailable;
  }

  file.write(reinterpret_cast<char const*>(blob.data()), static_cast<std::streamsize>(blob.size()));
  // Closing flushes, and a write or a flush that failed leaves the stream failed.
  file.close();

  if (!file) {
    return StorageError::kNotStored;
  }

  return utl::Status::Ok();
}

utl::Status Storage::Clear() {
  // A file that is not there is cleared already; remove() answers false for it, not an error.
  std::error_code error{};
  static_cast<void>(std::filesystem::remove(STORAGE_FILE_NAME, error));
  if (error) {
    return StorageError::kNotRemoved;
  }

  return utl::Status::Ok();
}
// NOLINTEND(readability-convert-member-functions-to-static)
