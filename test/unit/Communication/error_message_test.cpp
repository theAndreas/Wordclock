// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The error answers of error_message, as they are written into the answer of a command.

#include "Communication/error_message.h"

#include <gtest/gtest.h>

#include <string>

#include "Communication/CommunicationError.h"
#include "test/support/fixtures/unit/Communication/error_message_fixture.h"
#include "utl/command/command_answer.h"
#include "utl/status.h"

namespace {

/*!
 * Test that a refused call is answered with the id of the call and the code of the error, set
 * apart from the part behind it by one space, and that a call that succeeded is not answered: no
 * backend refuses one, so no command line reaches the form.
 */
TEST_F(ErrorMessageTest, AnswersARefusedCallWithItsId) {
  utl::Status const refused{CommunicationError::kBufferFull};
  EXPECT_EQ(Answered([&refused](utl::CommandAnswer& answer) {
              error_message::CheckStatusAndSend(answer, error_message::ApiType::kAnimationShow,
                                                refused, error_message::ErrorType::kDisplayPending);
              answer.PrintField('A', 1u);
            }),
            "Api=3:Error=6 A=1");
  EXPECT_EQ(Answered([](utl::CommandAnswer& answer) {
              error_message::CheckStatusAndSend(answer, error_message::ApiType::kAnimationShow,
                                                utl::Status::Ok(),
                                                error_message::ErrorType::kDisplayPending);
            }),
            "")
      << "a call that succeeded is not answered";
}

}  // namespace
