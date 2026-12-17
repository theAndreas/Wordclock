// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/Communication/error_message_test.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COMMUNICATION_ERROR_MESSAGE_FIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COMMUNICATION_ERROR_MESSAGE_FIXTURE_H_

#include <gtest/gtest.h>

#include <string>

#include "Communication/error_message.h"
#include "utl/command/command_answer.h"

class ErrorMessageTest : public testing::Test {
 protected:
  // What `print` writes into an answer of its own, each char as the console takes it.
  template <typename Print>
  static std::string Answered(Print print) {
    std::string text;
    auto put{[&text](char character) { text.push_back(character); }};
    utl::CommandAnswer answer{put};
    print(answer);
    return text;
  }
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_COMMUNICATION_ERROR_MESSAGE_FIXTURE_H_
