// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * Fuzzes what persistence::Load() makes of a stored blob that passes its own checks.
 *
 * A blob that fails them is thrown away whole, so fuzzing the bytes as they come would test
 * little more than a checksum: nearly every input would be refused at the door. What is worth
 * finding is a blob the format accepts and the modules should not - a flash cell that flipped
 * and a checksum that happens to agree, or a build that wrote a value this one has no use for.
 * So every input is made into a blob that passes: its bytes are laid over the blob a new clock
 * writes, and then the magic, the version and the checksum are put back.
 *
 * Where those three are is taken from the blob itself rather than from a copy of SettingsType,
 * which lives in Persistence.cpp and is meant to stay there. The magic and the version lie in
 * front of every member that changes its size and stay where they are; the checksum is the last
 * member, which leaves it at the last byte or, behind a byte of padding, the one before. Which of
 * them is found out once, by asking Load() which of them it accepts.
 *
 * After the load, each overlay is shown in turn, because the stored date, text and font of an
 * overlay are only read when it draws. For a few ticks each and not for its whole endurance: the
 * first frame is the one that reads them, and a tick is what an input costs - see CommandFuzz.cpp.
 */

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <ios>
#include <iostream>
#include <vector>

#include "Storage.h"
#include "test/fuzz/fuzz.h"
#include "utl/byte.h"
#include "utl/span.h"

namespace {
// The magic comes first, and two uint16_t after it, the calibration values.
constexpr size_t kMagicOffset{0u};
constexpr size_t kVersionOffset{6u};
// The checksum's farthest place from the end: behind the padding a uint16_t's alignment may add.
constexpr size_t kChecksumFarthestFromTheEnd{2u};
constexpr unsigned kTicksAfterTheLoad{8u};
constexpr unsigned kTicksPerOverlay{16u};

using BlobType = std::vector<utl::byte>;

BlobType ReadStoredBlob() {
  BlobType blob(Storage::kCapacity);
  std::ifstream file{STORAGE_FILE_NAME, std::ios::binary};
  if (!file) {
    return {};
  }
  // The whole file or less, so a short read is what ends it.
  file.read(reinterpret_cast<char*>(blob.data()), static_cast<std::streamsize>(blob.size()));
  blob.resize(static_cast<size_t>(file.gcount()));
  return blob;
}

/*
 * Ends the run with `reason` as a crash, which is how libFuzzer is told of a finding: it keeps the
 * input and stops. std::abort() is what the check bans, and what a fuzzer exists to call.
 */
[[noreturn]] void Stop(char const* reason) {
  std::cerr << "SettingsFuzz: " << reason << '\n';
  std::abort();  // NOLINT(bugprone-unsafe-functions)
}

utl::byte SumAllBut(BlobType const& blob, size_t skipped) {
  uint8_t sum{0u};
  for (size_t index{0u}; index < blob.size(); index++) {
    if (index != skipped) {
      sum = static_cast<uint8_t>(sum + utl::to_integer<uint8_t>(blob[index]));
    }
  }
  return static_cast<utl::byte>(sum);
}

bool IsAcceptedWithChecksumAt(BlobType blob, size_t checksum_offset) {
  // A byte that is not part of the header, changed so that a checksum in the wrong place
  // could not agree by accident.
  blob[kVersionOffset + 1u] =
      static_cast<utl::byte>(utl::to_integer<uint8_t>(blob[kVersionOffset + 1u]) + 1u);
  blob[checksum_offset] = SumAllBut(blob, checksum_offset);
  return Storage::GetInstance()
             .Write(utl::span<utl::byte const>{blob.data(), blob.size()})
             .IsOk() &&
         persistence::Load().IsOk();
}

struct LayoutType {
  BlobType fresh_blob;
  size_t checksum_offset;
};

/*
 * Stops the fuzzer when the blob is not what this file expects of it, rather than letting it run
 * on with every input refused - which would look exactly like a fuzzer that finds nothing.
 */
LayoutType FindLayout() {
  StartFromANewClock();
  if (!persistence::Save().IsOk()) {
    Stop("the store took no blob");
  }
  BlobType const fresh_blob = ReadStoredBlob();

  for (size_t from_the_end{1u}; from_the_end <= kChecksumFarthestFromTheEnd; from_the_end++) {
    if (fresh_blob.size() <= (kVersionOffset + from_the_end)) {
      break;
    }
    size_t const offset{fresh_blob.size() - from_the_end};
    if (IsAcceptedWithChecksumAt(fresh_blob, offset)) {
      return {fresh_blob, offset};
    }
  }
  Stop("the stored blob no longer has its checksum at its end");
}

LayoutType const& GetLayout() {
  static LayoutType const kLayout{FindLayout()};
  return kLayout;
}

BlobType ToAcceptedBlob(uint8_t const* data, size_t size) {
  LayoutType const& layout{GetLayout()};
  BlobType blob = layout.fresh_blob;

  for (size_t index{0u}; (index < size) && (index < blob.size()); index++) {
    blob[index] = static_cast<utl::byte>(data[index]);
  }
  blob[kMagicOffset] = layout.fresh_blob[kMagicOffset];
  blob[kMagicOffset + 1u] = layout.fresh_blob[kMagicOffset + 1u];
  blob[kVersionOffset] = layout.fresh_blob[kVersionOffset];
  blob[layout.checksum_offset] = SumAllBut(blob, layout.checksum_offset);
  return blob;
}

// What an overlay answers is not read: the fuzzer looks for a crash, not for an error.
void ShowEveryOverlay() {
  Overlays& overlays{Overlays::GetInstance()};
#if OVERLAYS_SUPPORT_DATE
  static_cast<void>(overlays.ShowDateNow());
  RunTicks(kTicksPerOverlay);
  static_cast<void>(overlays.Abort());
#endif
#if OVERLAYS_SUPPORT_TEMPERATURE
  static_cast<void>(overlays.ShowTemperatureNow());
  RunTicks(kTicksPerOverlay);
  static_cast<void>(overlays.Abort());
#endif
#if OVERLAYS_SUPPORT_TEXT
  static_cast<void>(overlays.ShowTextNow());
  RunTicks(kTicksPerOverlay);
  static_cast<void>(overlays.Abort());
#endif
#if OVERLAYS_SUPPORT_SHOWPIECE
  static_cast<void>(overlays.ShowShowpieceNow());
  RunTicks(kTicksPerOverlay);
  static_cast<void>(overlays.Abort());
#endif
}
}  // namespace

// NOLINTNEXTLINE(readability-identifier-naming)
extern "C" int LLVMFuzzerTestOneInput(uint8_t const* data, size_t size) {
  BlobType const blob = ToAcceptedBlob(data, size);
  StartFromANewClock();

  if (!Storage::GetInstance().Write(utl::span<utl::byte const>{blob.data(), blob.size()}).IsOk()) {
    return 0;
  }
  if (!persistence::Load().IsOk()) {
    Stop("a blob with the right header and checksum was refused");
  }
  RunTicks(kTicksAfterTheLoad);
  ShowEveryOverlay();
  return 0;
}
