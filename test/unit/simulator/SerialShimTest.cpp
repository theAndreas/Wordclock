// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The simulator's port speaks the firmware's Latin-1, as the hardware's ports do.

#include "sim/SerialShim.h"

#include <gtest/gtest.h>  // NOLINT(build/include_order)

#include <string_view>  // NOLINT(build/include_order)

#include "test/support/printers.h"

namespace {

/*!
 * Test that an answer with an umlaut, as the text overlay can hold one, converts whole from the
 * firmware's Latin-1 and back to the same bytes. The port took the firmware's Latin-1 bytes for
 * the locale's multibyte text, which under a UTF-8 locale left nothing of the answer, and handed
 * the line on as UTF-8, which the web front end then encoded a second time.
 */
TEST(SerialShimTest, SpeaksLatin1) {
  char const* const answer{
      "7 T=Gl\xFC"
      "ck"};
  wxString const text{SerialShim::FromFirmware(answer)};

  EXPECT_EQ(text, wxString::FromUTF8("7 T=Gl\xC3\xBC"
                                     "ck"))
      << "an answer with an umlaut must convert whole";
  EXPECT_EQ(std::string_view{SerialShim::ToFirmware(text).data()}, answer)
      << "and must reach the line sink as the same Latin-1 bytes";
  EXPECT_EQ(SerialShim::FromFirmware('\xFC'), wxString::FromUTF8("\xC3\xBC"))
      << "a single umlaut must convert as well";
}

}  // namespace
