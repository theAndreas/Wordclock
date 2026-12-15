// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Persistence/persistence_test.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_PERSISTENCE_PERSISTENCE_FIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_PERSISTENCE_PERSISTENCE_FIXTURE_H_

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <fstream>
#include <ios>

#include "sim/Storage.h"
#include "utl/byte.h"

// Every test ends with the store emptied, so that a second run starts where this one did.
class PersistenceTest : public testing::Test {
 protected:
  void TearDown() override {
    EXPECT_TRUE(Storage::GetInstance().Clear().IsOk())
        << "the test must leave the store as it found it";
  }

  /*
   * Reaches around Storage on purpose, which nothing else may: damaging a stored blob is
   * the one thing the store's own interface will not do, and rejecting a damaged one is
   * what has to be shown.
   */
  static bool DamageStoredChecksum() {
    std::array<utl::byte, Storage::kCapacity> blob{};
    size_t size{0u};

    {
      std::ifstream file{STORAGE_FILE_NAME, std::ios::binary};
      if (!file) {
        return false;
      }
      // The whole file or less, so a short read is what ends it and not a failure.
      file.read(reinterpret_cast<char*>(blob.data()), static_cast<std::streamsize>(blob.size()));
      if (file.bad() || (file.gcount() == 0)) {
        return false;
      }
      size = static_cast<size_t>(file.gcount());
    }

    /*
     * The last byte, which is behind every field the format names - so this flip leaves
     * magic and version intact and is caught only if the checksum really covers the whole
     * blob rather than the fields it happens to know about.
     */
    blob[size - 1u] = static_cast<utl::byte>(utl::to_integer<uint8_t>(blob[size - 1u]) + 1u);

    std::ofstream file{STORAGE_FILE_NAME, std::ios::binary | std::ios::trunc};
    file.write(reinterpret_cast<char const*>(blob.data()), static_cast<std::streamsize>(size));
    file.close();
    return static_cast<bool>(file);
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_PERSISTENCE_PERSISTENCE_FIXTURE_H_
