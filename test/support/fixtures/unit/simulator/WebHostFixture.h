// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// What the tests of test/unit/simulator/WebHostTest.cpp share.

#ifndef WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SIMULATOR_WEBHOSTFIXTURE_H_
#define WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SIMULATOR_WEBHOSTFIXTURE_H_

#include <gtest/gtest.h>  // NOLINT(build/include_order)

#include <array>   // NOLINT(build/include_order)
#include <string>  // NOLINT(build/include_order)

#include "sim/WebHost.h"

#ifndef _WIN32
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

// An exchange with the host over the loopback.
class WebHostTest : public testing::Test {
 protected:
#ifndef _WIN32
  // Sends `request` to the host over the loopback, runs one tick, and returns the whole answer;
  // empty if the case could not get a connection.
  static std::string Exchange(WebHost& host, std::string const& request) {
    int const client{socket(AF_INET, SOCK_STREAM, 0)};
    if (client < 0) {
      return {};
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(WEB_HOST_PORT);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    std::string answer;
    if ((connect(client, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0) &&
        (send(client, request.data(), request.size(), 0) == static_cast<ssize_t>(request.size()))) {
      host.Task();
      static constexpr size_t kChunkLength{512u};
      std::array<char, kChunkLength> chunk{};
      for (ssize_t read{recv(client, chunk.data(), chunk.size(), 0)}; read > 0;
           read = recv(client, chunk.data(), chunk.size(), 0)) {
        answer.append(chunk.data(), static_cast<size_t>(read));
      }
    }
    close(client);
    return answer;
  }
#endif
};

#endif  // WORDCLOCK_TEST_SUPPORT_FIXTURES_UNIT_SIMULATOR_WEBHOSTFIXTURE_H_
