// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// The simulator's web host, over a real socket on loopback.

#include "sim/WebHost.h"

#include <gtest/gtest.h>  // NOLINT(build/include_order)

#include <array>   // NOLINT(build/include_order)
#include <chrono>  // NOLINT(build/include_order)
#include <future>  // NOLINT(build/include_order)
#include <string>  // NOLINT(build/include_order)
#include <thread>  // NOLINT(build/include_order)

#include "WebFrontendError.h"
#include "test/support/printers.h"

#ifndef _WIN32
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

/*
 * A port that is taken is told apart from a server that did not start: the port is held by the
 * host's own first Begin(), which the second one must leave listening. Needs the port, as the
 * case below does.
 */
TEST(WebHostTest, RefusesAPortThatIsTaken) {
#ifndef _WIN32
  WebHost& host{WebHost::GetInstance()};

  if (!host.Begin().IsOk()) {
    GTEST_SKIP() << "port " << WEB_HOST_PORT << " is taken, the web host case needs it";
  }

  EXPECT_TRUE((host.Begin() == WebFrontendError::kPortTaken) && host.IsListening())
      << "a second Begin() finds the port taken and keeps the first listener";
  host.End();
#endif
}

/*
 * A connection that is opened and says nothing - what a browser does when it opens a socket
 * ahead of a request - must cost the tick a moment and not stop it. It used to stop it until
 * the browser closed the socket, and the window and every other client with it.
 *
 * Closed from a second thread after a few seconds, so that a host which does wait for it
 * ends this case late and failed rather than never. Needs the port, so a simulator left
 * open next to the tests skips the case rather than failing it.
 */
TEST(WebHostTest, OutlastsAnIdleConnection) {
#ifndef _WIN32
  WebHost& host{WebHost::GetInstance()};

  if (!host.Begin().IsOk()) {
    GTEST_SKIP() << "port " << WEB_HOST_PORT << " is taken, the web host case needs it";
  }

  int const idle{socket(AF_INET, SOCK_STREAM, 0)};
  if (idle < 0) {
    ADD_FAILURE() << "the case must get a socket of its own";
    host.End();
    return;
  }

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(WEB_HOST_PORT);
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  EXPECT_EQ(connect(idle, reinterpret_cast<sockaddr*>(&address), sizeof(address)), 0)
      << "the idle connection must reach the host";

  std::promise<void> task_done;
  std::thread closer{[idle, done = task_done.get_future()] {
    if (done.wait_for(std::chrono::seconds(3)) == std::future_status::timeout) {
      shutdown(idle, SHUT_RDWR);
    }
  }};

  auto const start{std::chrono::steady_clock::now()};
  host.Task();
  auto const elapsed{std::chrono::steady_clock::now() - start};

  task_done.set_value();
  closer.join();
  close(idle);
  host.End();

  EXPECT_LT(elapsed, std::chrono::seconds(1))
      << "an idle connection must not hold the tick until it closes";
#endif
}

#ifndef _WIN32
namespace {

// Sends `request` to the host over the loopback, runs one tick, and returns the whole answer;
// empty if the case could not get a connection.
std::string Exchange(WebHost& host, std::string const& request) {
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

}  // namespace
#endif

/*
 * The length an upload announces is read behind the blanks HTTP allows before it, a tab among
 * them, and one without digits counts as none - so the upload is not drained, and its request is
 * answered as any other that has no route. Needs the port, as the case above.
 */
TEST(WebHostTest, ReadsTheAnnouncedLength) {
#ifndef _WIN32
  WebHost& host{WebHost::GetInstance()};

  if (!host.Begin().IsOk()) {
    GTEST_SKIP() << "port " << WEB_HOST_PORT << " is taken, the web host case needs it";
  }

  std::string const refused{
      Exchange(host, "POST /update HTTP/1.1\r\nContent-Length: \t5\r\n\r\nhello")};
  EXPECT_EQ(refused.find("HTTP/1.1 400 Bad Request\r\n"), 0u)
      << "a short upload must be refused with a 400";
  EXPECT_NE(refused.find(R"({"ok":false,"error":"5 bytes is too small to be a firmware image"})"),
            std::string::npos)
      << "the refusal must name the bytes that arrived";

  std::string const unread{Exchange(host, "POST /update HTTP/1.1\r\nContent-Length: abc\r\n\r\n")};
  EXPECT_EQ(unread.find("HTTP/1.1 404 Not Found\r\n"), 0u)
      << "a length without digits must count as none";

  host.End();
#endif
}
