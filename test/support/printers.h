// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * GoogleTest's printers for the types the tests compare (testing.md TS-43). Every test file
 * includes this header, whether its checks compare a status or not: one that did not would
 * instantiate GoogleTest's printer for the same type without these, and the linker keeps either
 * of the two.
 */
#ifndef WORDCLOCK_TEST_SUPPORT_PRINTERS_H_
#define WORDCLOCK_TEST_SUPPORT_PRINTERS_H_

#include <ostream>
#include <string>

#include "utl/status.h"

// A Print that keeps what it is given, for the printers below.
class StringPrint final : public Print {
 public:
  size_t write(uint8_t value) override {
    text.push_back(static_cast<char>(value));
    return 1u;
  }

  std::string text;
};

/*
 * Found by argument-dependent lookup: a failed EXPECT_EQ on a status then shows "ok" or the error
 * as Utl prints it, group and code, where it would otherwise show the object's bytes.
 */
namespace utl {

inline void PrintTo(Status const& status, std::ostream* out) {
  StringPrint print;
  status.PrintTo(print);
  *out << print.text;
}

/*
 * A code, the other side of most of those comparisons, is printed as the status it makes. Through
 * operator<<, which GoogleTest falls back to: a PrintTo template for it would tie with
 * GoogleTest's own for any type, and the call would be ambiguous. One for the codes of Utl's
 * groups here, one for the firmware's, which are declared at global scope, there.
 */
template <typename Code>
auto operator<<(std::ostream& out, Code code) -> decltype(GetErrorTable(code), out) {
  PrintTo(Status{code}, &out);
  return out;
}

}  // namespace utl

template <typename Code>
auto operator<<(std::ostream& out, Code code) -> decltype(GetErrorTable(code), out) {
  utl::PrintTo(utl::Status{code}, &out);
  return out;
}

#endif  // WORDCLOCK_TEST_SUPPORT_PRINTERS_H_
