// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The copies and appends of string_tools at the ends of their buffers.

#include "Communication/string_tools.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "test/support/fixtures/unit/Communication/string_tools_fixture.h"
#include "test/support/printers.h"
#include "utl/array.h"
#include "utl/span.h"
#include "utl/string_view.h"

namespace {

/*!
 * Test that a copy is cut to what fits and terminated, and that a copy into a size of 0 writes
 * nothing: it has no room for the terminator, and used to write it before the buffer.
 */
TEST_F(StringToolsTest, CopiesWhatFitsAndNothingIntoNoRoom) {
  utl::array<char, 4u> buffer{"xyz"};
  string_tools::StringCopy(utl::span<char>{&buffer[1], 0u}, "abc");
  EXPECT_EQ(std::string_view{buffer.data()}, "xyz") << "a copy of size 0 writes nothing";

  string_tools::StringCopy(buffer, "abcdef");
  EXPECT_EQ(std::string_view{buffer.data()}, "abc") << "a copy is cut to the buffer and terminated";
}

/*!
 * Test that a copy of a view takes its characters only, not what follows them in the line it views,
 * as a text option does: cut to what fits, terminated, the rest of the buffer cleared; and that a
 * copy into a size of 0 writes nothing.
 */
TEST_F(StringToolsTest, CopiesAViewWithoutWhatFollowsIt) {
  std::string const line{"secret -A1"};
  utl::array<char, 8u> buffer{"xxxxxxx"};
  string_tools::StringCopy(buffer, utl::string_view{line.data(), 6u});
  EXPECT_EQ(std::string_view(buffer.data(), buffer.size()), (std::string_view{"secret\0\0", 8u}))
      << "a copy ends with its view, and the rest of the buffer is cleared";

  string_tools::StringCopy(buffer, utl::string_view{line.data(), line.size()});
  EXPECT_EQ(std::string_view{buffer.data()}, "secret ") << "a copy is cut to the buffer";

  string_tools::StringCopy(utl::span<char>{&buffer[1], 0u}, utl::string_view{"abc"});
  EXPECT_EQ(std::string_view{buffer.data()}, "secret ") << "a copy of size 0 writes nothing";
}

/*!
 * Test that an append that does not fit keeps what does and says so, which is what ends a chain
 * of them, and that a full buffer, one of size 0 and one without a terminator take nothing.
 */
TEST_F(StringToolsTest, AppendsWhatFitsAndSaysWhenItCuts) {
  utl::array<char, 6u> buffer{"ab"};
  EXPECT_TRUE(string_tools::StringAppend(buffer, "cd")) << "an append that fits is whole";
  EXPECT_EQ(std::string_view{buffer.data()}, "abcd") << "an append goes behind the string";
  EXPECT_FALSE(string_tools::StringAppend(buffer, "efg")) << "a cut append says so";
  EXPECT_EQ(std::string_view{buffer.data()}, "abcde") << "a cut append keeps what fits, terminated";
  EXPECT_FALSE(string_tools::StringAppend(buffer, "h")) << "a full buffer takes nothing";
  EXPECT_TRUE(string_tools::StringAppend(buffer, "")) << "nothing is whole in a full buffer";
  EXPECT_EQ(std::string_view{buffer.data()}, "abcde") << "a full buffer is left as it was";
  EXPECT_FALSE(string_tools::StringAppend(utl::span<char>{&buffer[1], 0u}, "x"))
      << "an append of size 0 says it is cut";
  EXPECT_EQ(std::string_view{buffer.data()}, "abcde") << "an append of size 0 writes nothing";

  utl::array<char, 3u> unterminated{{'a', 'b', 'c'}};
  EXPECT_FALSE(string_tools::StringAppend(unterminated, "x"))
      << "a buffer without a terminator takes nothing";
  EXPECT_EQ(unterminated[2], 'c') << "a buffer without a terminator is left as it was";
}

}  // namespace
