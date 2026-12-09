// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Serves the clock's two pages from the simulator, on localhost.
 */

#include "sim/WebHost.h"

#if WEB_FRONTEND_SUPPORT

#include <algorithm>
#include <cerrno>
#include <string>
#include <string_view>

#include "WebFrontend.h"
#include "WebFrontendError.h"
#include "sim/WebSocket.h"
#include "sim/WebTransport.h"
#include "sim/WordclockSerial.h"
#include "utl/charconv.h"
#include "utl/string_view.h"

// Local to this file, so Doxygen leaves it out.
/*! \cond */
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#define CLOSE_SOCKET closesocket
// What send() takes its length as: Winsock an int, POSIX a size_t.
using SendLengthType = int;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#define CLOSE_SOCKET close
using SendLengthType = size_t;
#endif
/*! \endcond */

WebHost::WebHost() {
  for (int& client : clients_) {
    client = kInvalidSocket;
  }
}

WebHost& WebHost::GetInstance() {
  static WebHost singleton_instance;
  return singleton_instance;
}

utl::Status WebHost::Begin() {
#ifdef _WIN32
  WSADATA winsock_data;
  if (WSAStartup(MAKEWORD(2, 2), &winsock_data) != 0) {
    return WebFrontendError::kNotStarted;
  }
#endif

  utl::Result<SocketType> const listener{OpenListener()};
  if (!listener.IsOk()) {
    return listener.status();
  }
  listener_ = listener.value();

  WordclockSerial::GetInstance().SetLineSink(SendLineToClients);

  Serial.println("Web: http://localhost:8080/");

  return utl::Status::Ok();
}

void WebHost::Task() {
  if (listener_ == kInvalidSocket) {
    return;
  }

  AcceptClients();
  for (size_t slot{0u}; slot < WEB_HOST_MAX_CLIENTS; slot++) {
    if (clients_[slot] != kInvalidSocket) {
      ReadClient(slot);
    }
  }
}

void WebHost::End() {
  for (size_t slot{0u}; slot < WEB_HOST_MAX_CLIENTS; slot++) {
    DropClient(slot);
  }

  if (listener_ != kInvalidSocket) {
    CLOSE_SOCKET(listener_);
    listener_ = kInvalidSocket;
  }
}

bool WebHost::IsListening() const { return listener_ != kInvalidSocket; }

bool WebHost::HasClients() const {
  return std::any_of(clients_.begin(), clients_.end(),
                     [](SocketType client) { return client != kInvalidSocket; });
}

void WebHost::SendToEveryClient(bool is_binary, std::string_view payload) {
  std::string const frame = WebSocket::EncodeFrame(is_binary, payload);

  for (int const client : clients_) {
    if (client != kInvalidSocket) {
      SendAll(client, frame);
    }
  }
}

void WebHost::SendResponse(SocketType socket, ResponseType const& response) {
  std::string header{"HTTP/1.1 "};
  header += response.status;
  header += "\r\nContent-Type: ";
  header += response.content_type;
  header += "\r\nContent-Length: ";
  header += std::to_string(response.length);
  header += "\r\n";
  if (response.is_gzipped) {
    header += "Content-Encoding: gzip\r\n";
  }
  header += "Connection: close\r\n\r\n";

  if (!SendAll(socket, header)) {
    return;
  }
  SendAll(socket, std::string_view{response.body, response.length});
}

/*
 * Answers every new connection. Keeps a connection that became a web socket, as long as there
 * is a free slot for it, and closes every other one. A connection that arrives with every slot
 * taken is closed unread.
 */
void WebHost::AcceptClients() {
  for (;;) {
    SocketType const accepted{accept(listener_, nullptr, nullptr)};
    if (accepted == kInvalidSocket) {
      return;
    }

    size_t const slot{FindFreeSlot()};
    if ((slot < WEB_HOST_MAX_CLIENTS) && ServeConnection(accepted)) {
      SetNonBlocking(accepted);
      clients_[slot] = accepted;
      pending_[slot].clear();
    } else {
      CLOSE_SOCKET(accepted);
    }
  }
}

/*
 * Reads what a web socket has to say - commands, and the close that ends one. Collects the
 * bytes until a frame is complete; a closed connection or a close frame drops the client. A
 * recv() that fails, or would block, leaves the client as it is.
 */
void WebHost::ReadClient(size_t slot) {
  std::array<char, kFrameChunkLength> chunk{};
  int const read{static_cast<int>(recv(clients_[slot], chunk.data(), chunk.size(), 0))};
  uint8_t opcode{0u};
  std::string payload;

  if (read == 0) {
    DropClient(slot);
    return;
  }
  if (read > 0) {
    pending_[slot].append(chunk.data(), static_cast<size_t>(read));
  }

  while (WebSocket::DecodeFrame(pending_[slot], opcode, payload)) {
    if (opcode == WebSocket::kCloseOpcode) {
      DropClient(slot);
      return;
    }
    if (opcode == WebSocket::kTextOpcode) {
      WebFrontend::InjectCommand(utl::string_view{payload.data(), payload.size()});
    }
  }
}

// Returns the first slot without a client, or WEB_HOST_MAX_CLIENTS when all are taken.
size_t WebHost::FindFreeSlot() const {
  size_t slot{0u};

  while ((slot < WEB_HOST_MAX_CLIENTS) && (clients_[slot] != kInvalidSocket)) {
    slot++;
  }
  return slot;
}

/*
 * Closes a web socket. Frees the slot and forgets what the client sent that was not yet a
 * whole frame. An empty slot is left alone, so that End() may call this on every one.
 */
void WebHost::DropClient(size_t slot) {
  if (clients_[slot] == kInvalidSocket) {
    return;
  }

  CLOSE_SOCKET(clients_[slot]);
  clients_[slot] = kInvalidSocket;
  pending_[slot].clear();
}

/*
 * Answers one accepted connection, and returns whether it stays, which only a web socket does.
 * An image is the one body that arrives here, and it comes in many packets rather than the one
 * every other request fits in, so an update is drained before it is answered. An update that
 * announces no body is answered as any other request, and there is no route for it there.
 */
bool WebHost::ServeConnection(SocketType socket) {
  SetBlocking(socket);
  SetReceiveTimeout(socket, kRequestTimeoutMs);
  std::string const request = ReadRequest(socket);
  if (request.empty()) {
    return false;
  }

  size_t const announced{IsUpdateRequest(request) ? GetAnnouncedLength(request) : 0u};
  if (announced > 0u) {
    SetReceiveTimeout(socket, kBodyTimeoutMs);
    AnswerUpdate(socket, DrainBody(socket, GetArrivedBodyLength(request), announced));
    return false;
  }
  return AnswerRequest(socket, request);
}

/*
 * Answers everything that is not an update, and returns whether the connection stays, which
 * only a web socket does. Opens a web socket on its path, writes the two JSON documents,
 * serves the assets, and gives every other path a 404. A request without a path, or a
 * handshake without a key, is closed unanswered.
 */
bool WebHost::AnswerRequest(SocketType socket, std::string const& request) {
  std::string path;
  std::string answer;

  if (!GetPath(request, path)) {
    return false;
  }

  if (path == kWebSocketPath) {
    if (!WebSocket::GetHandshakeAnswer(request, answer)) {
      return false;
    }
    if (!SendAll(socket, answer)) {
      return false;
    }
    WebFrontend::GetInstance().OnClientOpened();
    return true;
  }

  if ((path == "/commands") || (path == "/display")) {
    WebResponseBody body{socket, "application/json"};

    if (path == "/commands") {
      WebFrontend::WriteCommands(body);
    } else {
      WebFrontend::WriteDisplay(body);
    }
    return false;
  }

  if (SendAsset(socket, path)) {
    return false;
  }

  static constexpr char kNotFound[] = "no such route on the simulator\n";
  SendResponse(socket, ResponseType{"404 Not Found", "text/plain", kNotFound,
                                    sizeof(kNotFound) - 1u, false});
  return false;
}

/*
 * Answers POST /update, in the two shapes the panel reads. Nothing is installed and nothing is
 * written, and that is not a shortcut being taken: there is no second partition here and no
 * filesystem an image belongs in, so an honest answer is the most this can be. What it stands
 * in for is the whole of what the panel does - the progress on the way up, the two outcomes and
 * the shapes they arrive in - which is the one part of that card that cannot otherwise be tried
 * without a board.
 *
 * Refused below a size no real image is, so both answers are reachable: pick a small file to
 * see the failing path, a release image to see the other.
 */
void WebHost::AnswerUpdate(SocketType socket, size_t received) {
  static constexpr size_t kSmallestPlausibleImage{size_t{64u} * 1024u};

  if (received >= kSmallestPlausibleImage) {
    static constexpr char kAccepted[] = R"({"ok":true})";

    Serial.print("Web: update of ");
    static constexpr size_t kBytesPerKibibyte{1024u};
    Serial.print(static_cast<int>(received / kBytesPerKibibyte));
    Serial.println(" kB accepted - nothing was written, this is the simulator");
    SendResponse(socket, ResponseType{"200 OK", "application/json", kAccepted,
                                      sizeof(kAccepted) - 1u, false});
    return;
  }

  std::string const refused{R"({"ok":false,"error":")" + std::to_string(received) +
                            R"( bytes is too small to be a firmware image"})"};

  SendResponse(socket, ResponseType{"400 Bad Request", "application/json", refused.data(),
                                    refused.size(), false});
}

// Sends the embedded file served on `path`; false, with nothing sent, if no file is served
// there.
bool WebHost::SendAsset(SocketType socket, std::string const& path) {
  for (uint_fast8_t index{0u}; index < WebFrontend::GetNumberOfAssets(); index++) {
    WebFrontend::AssetType const& asset{WebFrontend::GetAsset(index)};

    if (path == asset.path) {
      SendResponse(socket, ResponseType{"200 OK", asset.content_type,
                                        reinterpret_cast<char const*>(asset.bytes), asset.size,
                                        asset.is_gzipped});
      return true;
    }
  }
  return false;
}

// Opens a listening socket on loopback, or says why it could not. Loopback only, for the
// reason Begin() gives.
utl::Result<WebHost::SocketType> WebHost::OpenListener() {
  SocketType const socket{::socket(AF_INET, SOCK_STREAM, 0)};
  if (socket == kInvalidSocket) {
    return WebFrontendError::kNotStarted;
  }

  // So a restart does not have to wait out the last connection's TIME_WAIT, which is a
  // minute of "port already in use" for a program somebody restarts constantly.
  int reuse{1};
  setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<char const*>(&reuse),
             sizeof(reuse));

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(WEB_HOST_PORT);
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  if (bind(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
    CLOSE_SOCKET(socket);
    Serial.println("Web: port 8080 is taken, the window runs without a browser");
    return WebFrontendError::kPortTaken;
  }
  if (listen(socket, kBacklog) != 0) {
    CLOSE_SOCKET(socket);
    return WebFrontendError::kNotStarted;
  }
  SetNonBlocking(socket);
  return socket;
}

/*
 * Reads an HTTP request up to the blank line after its headers, and returns it, or what arrived
 * of it before the connection closed or went quiet. There is no limit on its length.
 *
 * Read here and now, because it is one packet on loopback - but never waited for without end.
 * A connection that is opened and says nothing is not a broken browser but an ordinary one
 * opening a socket ahead of the request it may never make, and every recv() here blocks the
 * firmware's tick, so such a socket used to stop the window and every other client until the
 * browser closed it. The receive timeout set before this call is what ends the wait; what has
 * arrived by then is all there is.
 */
std::string WebHost::ReadRequest(SocketType socket) {
  std::string request;
  std::array<char, kRequestChunkLength> chunk{};

  while (request.find("\r\n\r\n") == std::string::npos) {
    int const read{static_cast<int>(recv(socket, chunk.data(), chunk.size(), 0))};

    if (read <= 0) {
      break;
    }
    request.append(chunk.data(), static_cast<size_t>(read));
  }
  return request;
}

/*
 * Finds the path in an HTTP request: what stands between the first two spaces of the request
 * line, a query string included. False if there are no two spaces; `path` is then left as
 * it was.
 */
bool WebHost::GetPath(std::string const& request, std::string& path) {
  size_t const start{request.find(' ')};
  size_t const end{(start == std::string::npos) ? std::string::npos
                                                : request.find(' ', start + 1u)};

  if (end == std::string::npos) {
    return false;
  }

  path = request.substr(start + 1u, end - start - 1u);
  return true;
}

// Tells POST /update from every other request. Asked of the route and not only of the header,
// so that a body on any other request is not mistaken for an image.
bool WebHost::IsUpdateRequest(std::string const& request) {
  return request.compare(0u, sizeof(kUpdateRequestLine) - 1u, kUpdateRequestLine) == 0;
}

/*
 * Returns the Content-Length the request announced, or 0 without one: absent means nothing
 * follows the headers. So a body can be read to its end rather than to whatever arrived in the
 * first packet.
 */
size_t WebHost::GetAnnouncedLength(std::string const& request) {
  std::string lowered(request);
  // ASCII alone, which header names are, and not tolower()'s locale.
  for (char& character : lowered) {
    if ((character >= 'A') && (character <= 'Z')) {
      character = static_cast<char>(character - 'A' + 'a');
    }
  }

  size_t const found{lowered.find(kLengthHeader)};
  if (found == std::string::npos) {
    return 0u;
  }

  size_t position{found + sizeof(kLengthHeader) - 1u};
  // The blanks HTTP allows before the value, which strtoul() used to skip.
  while ((position < request.size()) &&
         ((request[position] == ' ') || (request[position] == '\t'))) {
    position++;
  }
  // No digits leave it 0, the same as no header.
  utl::string_view value{request.data(), request.size()};
  value.remove_prefix(position);
  return utl::from_chars<size_t>(value).ValueOr(0u);
}

// Returns how much of the body came along in the packets that carried the headers: the bytes
// past the blank line, or 0 when the headers never ended.
size_t WebHost::GetArrivedBodyLength(std::string const& request) {
  size_t const header_end{request.find("\r\n\r\n")};
  return (header_end == std::string::npos) ? 0u : (request.size() - header_end - 4u);
}

/*
 * Reads the rest of a body and throws it away, and returns what arrived in all, short of
 * `announced` when the connection closed or went quiet early. Drained rather than parsed: what
 * the panel needs answered is how much of it turned up. Under its own, longer receive timeout
 * than the request: an upload that has started may pause between packets on its way through a
 * forwarded port, and cutting it short answers "too small" for an image that was not - while
 * one that announced more than it sends must still not hold the tick for good.
 */
size_t WebHost::DrainBody(SocketType socket, size_t received, size_t announced) {
  std::array<char, kRequestChunkLength> chunk{};

  while (received < announced) {
    int const read{static_cast<int>(recv(socket, chunk.data(), chunk.size(), 0))};

    if (read <= 0) {
      break;
    }
    received += static_cast<size_t>(read);
  }
  return received;
}

// Lets a socket return at once, so that polling it from the tick never stops the firmware.
// fcntl() takes and gives its flags as an int, POSIX's: through the bit class they would go to
// unsigned and back.
// NOLINTBEGIN(house-bitwise-in-bit-class)
void WebHost::SetNonBlocking(SocketType socket) {
#ifdef _WIN32
  u_long mode{1u};
  ioctlsocket(socket, FIONBIO, &mode);
#else
  // fcntl() takes and gives its flags as an int, and is variadic: POSIX has no other call for them.
  // NOLINTNEXTLINE(bugprone-signed-bitwise,cppcoreguidelines-pro-type-vararg)
  fcntl(socket, F_SETFL, fcntl(socket, F_GETFL, 0) | O_NONBLOCK);
#endif
}
// NOLINTEND(house-bitwise-in-bit-class)

/*
 * Lets a socket wait for its bytes. For a connection fresh from accept(), which on Windows has
 * the listener's properties - non-blocking among them - and on Linux has not. Left as it came,
 * it made the first recv() on Windows fail at once whenever the request was still on its way,
 * and the connection was closed unanswered; and the receive timeout, which only a blocking
 * socket heeds, would not have applied there at all. Said on both platforms, so that both read
 * the same way.
 */
// fcntl()'s flags again, as above.
// NOLINTBEGIN(house-bitwise-in-bit-class)
void WebHost::SetBlocking(SocketType socket) {
#ifdef _WIN32
  u_long mode{0u};
  ioctlsocket(socket, FIONBIO, &mode);
#else
  // NOLINTNEXTLINE(bugprone-signed-bitwise,cppcoreguidelines-pro-type-vararg): as above.
  fcntl(socket, F_SETFL, fcntl(socket, F_GETFL, 0) & ~O_NONBLOCK);
#endif
}
// NOLINTEND(house-bitwise-in-bit-class)

/*
 * Lets recv() on a blocking socket give up after `milliseconds` without bytes. A timeout on the
 * socket rather than a select() before every recv(): the read loops already end on a recv()
 * that returns nothing, so they need no change to end on one that waited long enough.
 */
void WebHost::SetReceiveTimeout(SocketType socket, unsigned milliseconds) {
#ifdef _WIN32
  const DWORD timeout{milliseconds};
#else
  static constexpr unsigned kMillisecondsPerSecond{1000u};
  static constexpr suseconds_t kMicrosecondsPerMillisecond{1000};
  timeval timeout{};
  timeout.tv_sec = static_cast<time_t>(milliseconds / kMillisecondsPerSecond);
  timeout.tv_usec =
      static_cast<suseconds_t>(milliseconds % kMillisecondsPerSecond) * kMicrosecondsPerMillisecond;
#endif
  setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char const*>(&timeout),
             sizeof(timeout));
}

/*
 * Sends all of a buffer, and returns false if the connection broke on the way. Everything or
 * an error, because a half-written frame is a broken connection rather than a short one.
 * Loopback takes all of it in one call in every case this serves; the loop is what makes that
 * an observation rather than an assumption. A send that would block is retried, except on
 * Windows, where it counts as broken and leaves what was already sent.
 */
bool WebHost::SendAll(SocketType socket, std::string_view data) {
  size_t sent{0u};

  while (sent < data.size()) {
    int const written{static_cast<int>(
        send(socket, &data[sent], static_cast<SendLengthType>(data.size() - sent), 0))};

    if (written > 0) {
      sent += static_cast<size_t>(written);
      continue;
    }
#ifndef _WIN32
    if ((written < 0) && ((errno == EAGAIN) || (errno == EWOULDBLOCK))) {
      continue;
    }
#endif
    return false;
  }
  return true;
}

// Hands a finished output line to the pages. Static because SerialShim takes a plain function
// pointer.
void WebHost::SendLineToClients(char const* line) { WebFrontend::BroadcastLine(line); }

/* The simulator's half of the contract WebFrontend.h states, in terms of the host above. */

WebTransport& WebTransport::GetInstance() {
  static WebTransport singleton_instance;
  return singleton_instance;
}

/*
 * Not static, though nothing in them reads a member: these stand in for the backends the
 * clock really runs on, and there the same call reaches a peripheral through instance
 * state. A stand-in that answered the check would have a different API from the thing it
 * stands in for, which is the one property it exists to keep.
 */
// NOLINTBEGIN(readability-convert-member-functions-to-static)
bool WebTransport::IsListening() const { return WebHost::GetInstance().IsListening(); }
bool WebTransport::HasClients() const { return WebHost::GetInstance().HasClients(); }

void WebTransport::SendText(utl::string_view text) {
  WebHost::GetInstance().SendToEveryClient(false, std::string_view{text.data(), text.size()});
}

void WebTransport::SendBinary(utl::span<utl::byte const> frame) {
  WebHost::GetInstance().SendToEveryClient(
      true, std::string_view{reinterpret_cast<char const*>(frame.data()), frame.size()});
}
// NOLINTEND(readability-convert-member-functions-to-static)

/*
 * Collected and sent whole. The two documents this carries are a few kilobytes at most and
 * go to loopback, so a Content-Length up front is simpler than a chunked encoding - and it is
 * what lets the browser show a progress that ends.
 */

WebResponseBody::WebResponseBody(int socket, char const* content_type)
    : socket_{socket}, content_type_{content_type} {}

void WebResponseBody::Write(utl::string_view text) { collected_.append(text.data(), text.size()); }

void WebResponseBody::Finish() {
  WebHost::SendResponse(socket_, WebHost::ResponseType{"200 OK", content_type_, collected_.data(),
                                                       collected_.size(), false});
}

#endif  // WEB_FRONTEND_SUPPORT
