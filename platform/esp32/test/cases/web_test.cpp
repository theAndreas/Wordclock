// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

// Drives the registered handlers the way the server reaches them - through the
// registration call - so WebInterface's own wiring is covered rather than bypassed.
#include <ESPmDNS.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "Arduino.h"
#include "Communication.h"
#include "Pixels.h"
#include "System.h"
#include "SystemError.h"
#include "Update.h"
#include "WebFrontend.h"
#include "WebFrontendError.h"
#include "WebInterface.h"
#include "WordclockSerial.h"
#include "utl/charconv_error.h"
#include "utl/string_view.h"

/*
 * A registered route as the server keeps it: the handler and the context handed back with
 * it. The context matters since the five files served unchanged share one handler and tell
 * each other apart by it - so a route is called through here rather than as a bare function
 * pointer, or every asset would answer as whichever was registered last.
 */
struct RouteType {
  httpd_handler_t handler = nullptr;
  void* context = nullptr;

  esp_err_t operator()(httpd_req_t* request) const {
    request->user_ctx = context;
    return handler(request);
  }

  // So a case can still ask whether a route was registered at all, which is what the
  // nullptr comparisons below are for.
  bool operator!=(std::nullptr_t) const { return handler != nullptr; }
  bool operator==(std::nullptr_t) const { return handler == nullptr; }
};

static RouteType socket_handler;
static RouteType root_handler;
static RouteType commands_handler;
static RouteType display_handler;
static RouteType manifest_handler;
static RouteType icon192_handler;
static RouteType icon512_handler;
static RouteType update_handler;
static RouteType console_handler;
static std::string sent_type;    // NOLINT(runtime/string)
static std::string sent_status;  // NOLINT(runtime/string)
/* Every header a handler set, by name - the gate's WWW-Authenticate is read out of here. */
static std::map<std::string, std::string> sent_headers;
// The body the next upload is to be fed, and how much of it the stub is willing to hand
// over - short of the announced length is a connection that went away mid-upload.
static std::string body;  // NOLINT(runtime/string)
static size_t body_offset = 0u;
static size_t body_limit = 0u;
static std::string pending_frame;  // NOLINT(runtime/string)
static std::vector<std::string> sent;
static std::string root_body;      // NOLINT(runtime/string)
static std::string root_encoding;  // NOLINT(runtime/string)
static std::string chunked;        // NOLINT(runtime/string)

// Set to have the framework refuse to start the server.
static bool server_refused = false;

esp_err_t httpd_start(httpd_handle_t* h, httpd_config_t const*) {
  if (server_refused) {
    return ESP_FAIL;
  }
  *h = reinterpret_cast<httpd_handle_t>(1);
  return ESP_OK;
}

esp_err_t httpd_register_uri_handler(httpd_handle_t, httpd_uri_t const* u) {
  RouteType const route{u->handler, u->user_ctx};

  if (strcmp(u->uri, "/ws") == 0) {
    socket_handler = route;
  } else if (strcmp(u->uri, "/commands") == 0) {
    commands_handler = route;
  } else if (strcmp(u->uri, "/display") == 0) {
    display_handler = route;
  } else if (strcmp(u->uri, "/manifest.webmanifest") == 0) {
    manifest_handler = route;
  } else if (strcmp(u->uri, "/icon-192.png") == 0) {
    icon192_handler = route;
  } else if (strcmp(u->uri, "/icon-512.png") == 0) {
    icon512_handler = route;
  } else if (strcmp(u->uri, "/update") == 0) {
    update_handler = route;
  } else if (strcmp(u->uri, "/console") == 0) {
    console_handler = route;
  } else {
    root_handler = route;
  }
  return ESP_OK;
}

esp_err_t httpd_resp_set_type(httpd_req_t*, char const* t) {
  sent_type = t;
  return ESP_OK;
}

esp_err_t httpd_resp_set_hdr(httpd_req_t*, char const* k, char const* v) {
  if (strcmp(k, "Content-Encoding") == 0) {
    root_encoding = v;
  }
  sent_headers[k] = v;
  return ESP_OK;
}

esp_err_t httpd_resp_set_status(httpd_req_t*, char const* s) {
  sent_status = s;
  return ESP_OK;
}

/* The Authorization header the next request is to carry, empty for a request without one. */
static std::string authorization;  // NOLINT(runtime/string)

esp_err_t httpd_req_get_hdr_value_str(httpd_req_t*, char const* field, char* target,
                                      size_t capacity) {
  if ((strcmp(field, "Authorization") != 0) || authorization.empty()) {
    return ESP_FAIL;
  }
  if (authorization.size() >= capacity) {
    return ESP_FAIL;
  }

  memcpy(target, authorization.c_str(), authorization.size() + 1u);
  return ESP_OK;
}

esp_err_t httpd_resp_send(httpd_req_t*, char const* b, ssize_t n) {
  /*
   * The update route answers with the framework's "until the terminator" sentinel, the
   * others with a length - and a body of bytes may hold a zero, so the two cannot be
   * collapsed into strlen().
   */
  root_body.assign(b, (n == HTTPD_RESP_USE_STRLEN) ? strlen(b) : static_cast<size_t>(n));
  return ESP_OK;
}

// Hands over the prepared body a chunk at a time, and stops at body_limit rather than at its
// end - which is how a dropped connection is reached without a socket to drop.
int httpd_req_recv(httpd_req_t*, char* target, size_t max) {
  if (body_offset >= body_limit) {
    return 0;
  }

  size_t const take = std::min(max, body_limit - body_offset);
  memcpy(target, body.data() + body_offset, take);
  body_offset += take;

  return static_cast<int>(take);
}

esp_err_t httpd_resp_send_chunk(httpd_req_t*, char const* b, ssize_t n) {
  if (b != nullptr) {
    chunked.append(b, static_cast<size_t>(n));
  }
  return ESP_OK;
}

int httpd_req_to_sockfd(httpd_req_t*) { return 7; }

esp_err_t httpd_ws_recv_frame(httpd_req_t*, httpd_ws_frame_t* f, size_t max) {
  if (pending_frame.size() > max) {
    return -1;
  }
  memcpy(f->payload, pending_frame.data(), pending_frame.size());
  f->len = pending_frame.size();
  f->type = HTTPD_WS_TYPE_TEXT;
  return ESP_OK;
}

static std::vector<std::string> sent_binary;
// The descriptor each frame went to, so a test can ask who was served rather than only how
// many frames left - the answer differs once more than one client is registered.
static std::vector<int> sent_binary_to;

esp_err_t httpd_ws_send_frame_async(httpd_handle_t, int descriptor, httpd_ws_frame_t* f) {
  std::string payload(reinterpret_cast<char const*>(f->payload), f->len);

  if (f->type == HTTPD_WS_TYPE_BINARY) {
    sent_binary.push_back(payload);
    sent_binary_to.push_back(descriptor);
  } else {
    sent.push_back(payload);
  }
  return ESP_OK;
}

static size_t FramesSentTo(int descriptor) {
  size_t count = 0u;
  for (int const to : sent_binary_to) {
    if (to == descriptor) {
      count++;
    }
  }
  return count;
}

/*
 * Enough of a parse to say the document is well formed: brackets balanced and no string
 * left open. A browser would refuse the whole thing otherwise, and that failure looks
 * like a broken server rather than a broken label.
 */
static bool IsBalancedJson(std::string const& text) {
  int depth = 0;
  bool in_string = false;

  for (size_t index = 0u; index < text.size(); index++) {
    char const character = text[index];

    if (in_string) {
      if (character == '\\') {
        index++;
      } else if (character == '"') {
        in_string = false;
      }
      continue;
    }
    if (character == '"') {
      in_string = true;
    } else if ((character == '[') || (character == '{')) {
      depth++;
    } else if ((character == ']') || (character == '}')) {
      depth--;
      if (depth < 0) {
        return false;
      }
    }
  }
  return (depth == 0) && !in_string;
}

namespace {

// A request of the given method, as the server hands one to a handler.
httpd_req_t Request(httpd_method_t method) {
  httpd_req_t request{};
  request.method = method;
  return request;
}

/*
 * The server as a clock starts it: every route registered, no console password, and nothing
 * answered yet. Begin() registers its routes again on every call, so each case starts it.
 */
void StartServer() {
  server_refused = false;
  authorization.clear();
  sent_status.clear();
  root_body.clear();
  root_encoding.clear();
  chunked.clear();
  sent_type.clear();
  sent_headers.clear();
  EXPECT_TRUE(WebInterface::GetInstance().Begin().IsOk())
      << "the server starts and registers its handlers";
  // Only a password that is there is cleared, so that a case on a clock that never had one reads
  // the store as it ships.
  if (System::GetInstance().IsConsoleProtected()) {
    EXPECT_TRUE(System::GetInstance().SetConsolePassword("").IsOk())
        << "and the console has no password";
  }
}

// A client, by the handshake that registers it, so that answers have somewhere to go.
void Connect() {
  httpd_req_t request{Request(HTTP_GET)};
  socket_handler(&request);
}

// The answer to a command frame from the client, read off what went out over the socket.
bool IsAnswered(char const* frame, char const* answer) {
  sent.clear();
  pending_frame = frame;
  httpd_req_t request{Request(HTTP_POST)};
  EXPECT_EQ(socket_handler(&request), ESP_OK) << "the command frame is accepted";

  Communication& communication{Communication::GetInstance()};
  communication.Task();
  communication.Task();
  return std::any_of(sent.begin(), sent.end(), [answer](std::string const& line) {
    return line.find(answer) != std::string::npos;
  });
}

constexpr unsigned kInterval{WEB_FRONTEND_FRAME_INTERVAL_TICKS};

void RunIntervals(unsigned count) {
  for (unsigned tick{0u}; tick < (count * kInterval); tick++) {
    WebInterface::GetInstance().BroadcastFrame();
  }
}

// What a client watching is owed: whatever is owed now is sent and forgotten, so a case counts
// from nothing.
void DrainFrames() {
  RunIntervals(1u);
  sent_binary.clear();
  sent_binary_to.clear();
}

/*
 * An upload of `image`, of which the connection delivers `deliver` bytes. Short of the image
 * is a connection that went away mid-upload.
 */
void Upload(std::string const& image, size_t deliver) {
  Update.forget();
  body = image;
  body_offset = 0u;
  body_limit = deliver;
  sent_status.clear();

  httpd_req_t post{Request(HTTP_POST)};
  post.content_len = image.size();
  update_handler(&post);
}

// A GET of a route, carrying `header` as its Authorization, or none for a null one.
void Fetch(RouteType const& route, char const* header) {
  authorization = (header == nullptr) ? "" : header;
  sent_status.clear();
  root_body.clear();
  httpd_req_t get{Request(HTTP_GET)};
  route(&get);
}

}  // namespace

TEST(WebTest, RegistersNothingOnAServerTheFrameworkRefuses) {
  socket_handler = RouteType{};
  server_refused = true;
  EXPECT_TRUE((WebInterface::GetInstance().Begin() == WebFrontendError::kNotStarted) &&
              (socket_handler == nullptr))
      << "a server the framework will not start is refused, with nothing registered";
  server_refused = false;
}

TEST(WebTest, RegistersEveryRoute) {
  StartServer();

  EXPECT_TRUE((socket_handler != nullptr) && (root_handler != nullptr) &&
              (commands_handler != nullptr) && (display_handler != nullptr))
      << "all four handlers were registered";
  // Separately, because the server's own handler limit is what would drop these: it is a
  // number in the configuration, and one route past it is refused rather than reported.
  EXPECT_TRUE((manifest_handler != nullptr) && (icon192_handler != nullptr) &&
              (icon512_handler != nullptr) && (update_handler != nullptr))
      << "and the four added since fit under the handler limit as well";
  /*
   * The ninth, which is the one that pushed the limit past its default: "/" is the panel and
   * the console moved here, so a missing registration would answer 404 on the page that
   * everything the panel does not cover goes through.
   */
  EXPECT_NE(console_handler, nullptr) << "and the console's own route fits too";
}

/*
 * The two pages: both gzipped, both announced as such, and not the same bytes - "/" is the
 * panel and "/console" the generated console. Told apart by their titles, because that is what
 * a browser would show and what a swapped pair of pointers would get wrong while every other
 * check here still passed.
 */
TEST(WebTest, ServesTwoGzippedPages) {
  StartServer();
  httpd_req_t request{Request(HTTP_GET)};

  console_handler(&request);
  std::string const console{root_body};
  EXPECT_EQ(root_encoding, "gzip") << "the console is announced as gzip";
  EXPECT_GT(console.size(), 100u) << "and is a page";

  root_handler(&request);
  EXPECT_EQ(root_encoding, "gzip") << "the page is announced as gzip";
  EXPECT_TRUE((root_body.size() > 100u) && (static_cast<unsigned char>(root_body[0]) == 0x1fu) &&
              (static_cast<unsigned char>(root_body[1]) == 0x8bu))
      << "the page really is a gzip stream";
  EXPECT_NE(root_body, console) << "and the two routes are two different pages";
}

// A browser reads the manifest, so the type is part of the answer and not decoration.
TEST(WebTest, ServesTheManifest) {
  StartServer();
  httpd_req_t request{Request(HTTP_GET)};

  manifest_handler(&request);
  EXPECT_EQ(sent_type, "application/manifest+json") << "the manifest is announced as a manifest";
  EXPECT_TRUE(root_encoding.empty()) << "and sent as it is, not gzipped";
  std::string const manifest{root_body};
  EXPECT_TRUE(IsBalancedJson(manifest)) << "the manifest is well formed JSON";
  EXPECT_TRUE((manifest.find("\"display\"") != std::string::npos) &&
              (manifest.find("standalone") != std::string::npos))
      << "it asks to start without an address bar";
  EXPECT_TRUE((manifest.find("icon-192.png") != std::string::npos) &&
              (manifest.find("icon-512.png") != std::string::npos))
      << "it names both icons";
  // Relative, because the clock answers on whatever address it was given: an absolute
  // start_url baked in here would send an installed console to a different clock.
  EXPECT_NE(manifest.find("\"start_url\": \".\""), std::string::npos)
      << "and starts at a relative URL";
}

// Sent as they are, which is what a PNG wants.
TEST(WebTest, ServesTheIcons) {
  StartServer();
  httpd_req_t request{Request(HTTP_GET)};

  icon192_handler(&request);
  EXPECT_EQ(sent_type, "image/png") << "the small icon is announced as a PNG";
  EXPECT_TRUE(root_encoding.empty()) << "and not as gzip, a PNG being deflated already";
  EXPECT_TRUE((root_body.size() > 500u) && (root_body.compare(1u, 3u, "PNG") == 0))
      << "and really is one";

  icon512_handler(&request);
  EXPECT_TRUE((root_body.size() > 5000u) && (root_body.compare(1u, 3u, "PNG") == 0))
      << "the large icon is a PNG too, and the larger of the two";
}

// The catalog, generated from the real table.
TEST(WebTest, ServesTheCatalog) {
  StartServer();
  httpd_req_t request{Request(HTTP_GET)};

  commands_handler(&request);
  EXPECT_TRUE(!chunked.empty() && (chunked.front() == '[') && (chunked.back() == ']'))
      << "the catalog is a JSON array";
  EXPECT_TRUE(IsBalancedJson(chunked)) << "its brackets and strings are balanced";
  EXPECT_NE(chunked.find("\"number\":3"), std::string::npos)
      << "it carries the display brightness command";
  EXPECT_NE(chunked.find("\"short\":\"B\""), std::string::npos)
      << "it carries an option short name";
  EXPECT_NE(chunked.find("\"max\":255"), std::string::npos) << "it carries the ranges";
  EXPECT_NE(chunked.find("\"values\":["), std::string::npos)
      << "it carries named values for the enumerations";
  // Without this the page would offer the status fields as inputs, and a value typed
  // into one of them would come back as "parameter unknown".
  EXPECT_NE(chunked.find("\"readonly\":true"), std::string::npos)
      << "it marks the fields that only appear in answers";
}

// The panel description: shape and letters, the letters as UTF-8.
TEST(WebTest, DescribesThePanel) {
  StartServer();
  httpd_req_t request{Request(HTTP_GET)};

  display_handler(&request);
  EXPECT_TRUE(IsBalancedJson(chunked)) << "the display description is well formed";
  EXPECT_NE(chunked.find("\"columns\":11"), std::string::npos) << "it carries the column count";
  EXPECT_NE(chunked.find("\"rows\":10"), std::string::npos) << "it carries the row count";
  EXPECT_NE(chunked.find("ESKISTLF"), std::string::npos) << "it carries the letters";
  // U with an umlaut is 0xDC in the firmware's table and has to arrive as two UTF-8 bytes;
  // the raw byte would make the whole document invalid.
  EXPECT_NE(chunked.find("\xc3\x9c"), std::string::npos) << "the umlauts arrive as UTF-8";
  EXPECT_EQ(chunked.find("\xdc"), std::string::npos) << "no raw Latin-1 byte escapes into the JSON";
}

// A frame without a terminator - the bridge has to add it.
TEST(WebTest, AnswersACommandOverTheSocket) {
  StartServer();
  Connect();

  EXPECT_TRUE(IsAnswered("3 -B200", "B=200")) << "the answer came back over the socket";
}

/*
 * An answer carrying a Latin-1 byte, which is what the overlay text command answers with once
 * somebody sets a text with an umlaut in it - the thing the font tables carry umlauts for. A
 * web socket text frame has to be valid UTF-8, so a raw 0xFC here does not draw one character
 * wrong, it makes the browser close the connection.
 *
 * The strings are split around the escapes on purpose: "\xFCck" would swallow the c as a
 * further hex digit and stop compiling.
 */
TEST(WebTest, SendsALatin1AnswerAsUtf8) {
  StartServer();
  Connect();

  sent.clear();
  WebInterface::GetInstance().BroadcastLine(
      "T=Gl\xFC"
      "ck");
  EXPECT_FALSE(sent.empty()) << "an answer with an umlaut is sent at all";
  EXPECT_TRUE(!sent.empty() && (sent.back() == "T=Gl\xC3\xBC"
                                               "ck"))
      << "a Latin-1 byte in an answer leaves as UTF-8";
  EXPECT_TRUE(!sent.empty() && (sent.back().find('\xFC') == std::string::npos))
      << "and no raw Latin-1 byte survives into the frame";
}

/*
 * The way in, the other half of the same round trip. A browser's text frame is UTF-8 and the
 * firmware's text is Latin-1; taken as it arrived, the u with an umlaut was stored as the two
 * bytes 0xC3 0xBC, which the font has no glyph for, and came back out widened a second time.
 */
TEST(WebTest, TakesAUtf8CommandAsLatin1) {
  StartServer();
  Connect();

  EXPECT_TRUE(IsAnswered("7 -TGr\xC3\xBCn", "T=Gr\xC3\xBCn S="))
      << "an umlaut sent as UTF-8 comes back as the same UTF-8, encoded once";
}

TEST(WebTest, SendsTheDisplayFrameOnAChangeOnly) {
  Pixels& pixels{Pixels::GetInstance()};

  StartServer();
  pixels.EnablePixels();
  pixels.SetPixel(0u, 0u, 0u, 0u);
  Connect();
  DrainFrames();

  RunIntervals(3u);
  EXPECT_TRUE(sent_binary.empty()) << "a display that never changed sends no frame";

  pixels.SetPixel(0u, 10u, 20u, 30u);
  RunIntervals(3u);
  ASSERT_EQ(sent_binary.size(), 1u) << "a change is sent once and not repeated";

  auto const* frame{reinterpret_cast<unsigned char const*>(sent_binary[0].data())};
  EXPECT_EQ(sent_binary[0].size(), 110u * 3u) << "the frame is 110 * 3 bytes";
  EXPECT_TRUE((frame[0] == 20u) && (frame[1] == 10u) && (frame[2] == 30u))
      << "the frame carries green, red, blue like the strip";

  sent_binary.clear();
  pixels.DisablePixels();
  RunIntervals(1u);
  bool const browser_dark{!sent_binary.empty() &&
                          std::all_of(sent_binary[0].begin(), sent_binary[0].end(),
                                      [](char value) { return value == 0; })};
  EXPECT_TRUE(browser_dark) << "disabling the display also blanks the browser frame";

  sent_binary.clear();
  pixels.EnablePixels();
  RunIntervals(1u);
  EXPECT_TRUE(!sent_binary.empty() && (static_cast<unsigned char>(sent_binary[0][0]) == 20u) &&
              (static_cast<unsigned char>(sent_binary[0][1]) == 10u) &&
              (static_cast<unsigned char>(sent_binary[0][2]) == 30u))
      << "enabling the display restores the browser frame";
}

/*
 * A client arriving between two changes still has to be shown the panel - and every client
 * that is already watching gets the same frame, which is why this counts by descriptor rather
 * than by frames.
 */
TEST(WebTest, ShowsAClientThatArrivesTheStandingDisplay) {
  WebInterface& web{WebInterface::GetInstance()};

  StartServer();
  Connect();
  DrainFrames();

  web.OnClientOpened(9);
  RunIntervals(1u);
  EXPECT_EQ(FramesSentTo(9), 1u) << "a client that arrives is shown the standing display";
  EXPECT_EQ(FramesSentTo(7), 1u) << "and the one already watching gets it too";

  // A descriptor the system handed out again is a new client, not the old one, so it also
  // has to be shown the panel - the early return on the duplicate used to skip that.
  sent_binary.clear();
  sent_binary_to.clear();
  web.OnClientOpened(9);
  RunIntervals(1u);
  EXPECT_EQ(FramesSentTo(9), 1u) << "a reused descriptor counts as a client arriving";

  // And leaves again, or every frame of the cases after this one would go out twice.
  web.OnClientClosed(9);
}

// Changed on every tick, and still one frame per interval rather than one per tick.
TEST(WebTest, SendsOneFramePerIntervalAtMost) {
  WebInterface& web{WebInterface::GetInstance()};

  StartServer();
  Connect();
  DrainFrames();

  for (unsigned tick{0u}; tick < (4u * kInterval); tick++) {
    Pixels::GetInstance().SetPixel(1u, static_cast<uint8_t>(tick + 1u), 0u, 0u);
    web.BroadcastFrame();
  }
  EXPECT_EQ(FramesSentTo(7), 4u) << "a display changing every tick still sends one per interval";
}

// An oversized frame must be refused whole rather than truncated into the parser.
TEST(WebTest, RefusesAnOversizedFrame) {
  StartServer();
  Connect();

  pending_frame.assign(WEB_FRONTEND_MAX_FRAME_LENGTH + 10u, 'x');
  httpd_req_t request{Request(HTTP_POST)};
  EXPECT_NE(socket_handler(&request), ESP_OK) << "an oversized frame is refused";
}

/*
 * A command goes in with its end or not at all. Taken without its end, it was read together
 * with the command after it: the buffer here has room for "3 -B7" and not for its end.
 */
TEST(WebTest, TakesNoCommandWhoseEndDoesNotFit) {
  WordclockSerial& port{WordclockSerial::GetInstance()};
  while (port.available() > 0) {
    static_cast<void>(port.read());
  }

  std::string const waiting(WORDCLOCK_SERIAL_INJECT_BUFFER_SIZE - 1u - 5u, 'w');
  ASSERT_TRUE(port.Inject(utl::string_view{waiting.data(), waiting.size()}).IsOk())
      << "the buffer is filled to its last slots";
  WebFrontend::InjectCommand("3 -B7");
  std::string read;
  while (port.available() > 0) {
    read.push_back(static_cast<char>(port.read()));
  }
  EXPECT_EQ(read, waiting) << "a command whose end does not fit is not taken at all";
}

/*
 * The firmware update. What a host can say about this is the sequence: begun with the size the
 * request announced, written what arrived, ended only when all of it did, and the reboot asked
 * for afterwards rather than taken inside the handler. Whether the bytes land in the other
 * partition is the framework's business and no test here can speak to it.
 *
 * An image of no particular content: what is being checked is the byte count, and the header
 * the real Update would insist on is the framework's check rather than this.
 */
TEST(WebTest, InstallsACompleteImage) {
  std::string const image(4096u, '\xe9');

  StartServer();
  ESP.Restarted = false;
  Upload(image, image.size());
  EXPECT_EQ(sent_status, "200 OK") << "a complete image is accepted";
  EXPECT_EQ(root_body, "{\"ok\":true}") << "and answered so the page can say it landed";
  EXPECT_EQ(Update.Announced, image.size())
      << "the partition is claimed for the size the request announced";
  EXPECT_EQ(Update.Written, image.size()) << "every byte that arrived was written";
  EXPECT_TRUE(Update.Ended && !Update.Aborted)
      << "and the image was finished rather than abandoned";

  // The reboot is the point of the deferral: asked for here, carried out by the tick after
  // the answer has gone out. A handler that restarted on the spot would send nothing.
  EXPECT_FALSE(ESP.Restarted) << "the handler does not restart the controller itself";
  System::GetInstance().PerformPendingRestart();
  EXPECT_TRUE(ESP.Restarted) << "the tick after the answer does";
}

/*
 * Half an image, which is what a connection that goes away mid-upload leaves. The clock has to
 * keep running what it was running, so nothing may be finished and the partition has to be
 * given back.
 */
TEST(WebTest, AbandonsAnImageCutShort) {
  std::string const image(4096u, '\xe9');

  StartServer();
  Upload(image, image.size() / 2u);
  EXPECT_EQ(sent_status, "400 Bad Request") << "an upload that stops halfway is refused";
  EXPECT_FALSE(Update.Ended) << "nothing is finished on a partial image";
  EXPECT_TRUE(Update.Aborted) << "and the partition is released rather than left claimed";
  EXPECT_NE(root_body.find("stopped before"), std::string::npos)
      << "with a reason that says what happened rather than that something did";
}

/*
 * Refused before a byte is written, which is what an image too large for the partition does -
 * the factory file instead of the OTA one, most likely. The reason is the framework's own
 * text, because it is the one that names which limit was hit.
 */
TEST(WebTest, RefusesAnImageThePartitionCannotHold) {
  std::string const image(4096u, '\xe9');

  StartServer();
  Update.forget();
  Update.RefuseBegin = true;
  Update.Error = "Not Enough Space";
  body = image;
  body_offset = 0u;
  body_limit = image.size();
  httpd_req_t post{Request(HTTP_POST)};
  post.content_len = image.size();
  update_handler(&post);
  Update.RefuseBegin = false;

  EXPECT_EQ(sent_status, "400 Bad Request") << "an image the partition cannot hold is refused";
  EXPECT_EQ(Update.Written, 0u) << "before anything is written";
  EXPECT_NE(root_body.find("Not Enough Space"), std::string::npos)
      << "and the framework's reason is passed on";
}

// No body at all, which is what an empty file picker sends. Refused without claiming the
// partition, or a mis-click would take the running firmware's spare with it.
TEST(WebTest, RefusesARequestWithNoImage) {
  StartServer();
  Update.forget();
  httpd_req_t post{Request(HTTP_POST)};
  post.content_len = 0u;
  update_handler(&post);

  EXPECT_EQ(sent_status, "400 Bad Request") << "a request with no image is refused";
  EXPECT_FALSE(Update.Begun) << "and does not claim the partition to find that out";
}

/*
 * The signal strength, read only on a joined network. -128 dBm fills its buffer; a number
 * longer than that is refused, and the digits that fitted are not left behind.
 */
TEST(WebTest, WritesTheSignalStrengthWholeOrNotAtAll) {
  System const& system{System::GetInstance()};
  char quality[System::kLinkQualityStringLength]{'x'};

  WiFi.Status = WL_IDLE_STATUS;
  EXPECT_TRUE((system.GetLinkQuality(quality) == SystemError::kNotJoined) && (quality[0] == '\0'))
      << "no signal strength off a network";
  WiFi.Status = WL_CONNECTED;
  WiFi.Rssi = -128;
  EXPECT_TRUE(system.GetLinkQuality(quality).IsOk() && (strcmp(quality, "-128") == 0))
      << "the signal strength is written whole";
  WiFi.Rssi = -10000;
  EXPECT_TRUE((system.GetLinkQuality(quality) == utl::CharconvError::kValueTooLarge) &&
              (quality[0] == '\0'))
      << "and one too long for the buffer is refused, leaving it empty";
  WiFi.Rssi = 0;
  WiFi.Status = WL_IDLE_STATUS;
}

/*
 * The console password. What this can say on a host is the gate: who is refused, who is let
 * through, and that every route goes through the same door. What it cannot say is whether
 * base64 over plain http is worth anything - it is not encryption, and the backend's notes say
 * so.
 */
TEST(WebTest, AnswersEverybodyWithNoPassword) {
  StartServer();

  // The state a clock ships in, and the one an update must not change.
  EXPECT_FALSE(System::GetInstance().IsConsoleProtected())
      << "a clock with no password is not protected";
  Fetch(root_handler, nullptr);
  EXPECT_TRUE(sent_status.empty()) << "and answers a request that carries no credential";

  /*
   * The console goes through the same door, and it is worth asking separately: both pages
   * come out of one sendPage(), and a gate that had stayed in the old handler would now be in
   * one of the two callers and not in the other.
   */
  Fetch(console_handler, nullptr);
  EXPECT_TRUE(sent_status.empty()) << "and so does the console";
}

TEST(WebTest, LetsOnlyTheRightCredentialThrough) {
  StartServer();

  EXPECT_TRUE(System::GetInstance().SetConsolePassword("hunter2").IsOk())
      << "a password can be stored";
  EXPECT_TRUE(System::GetInstance().IsConsoleProtected()) << "which is what protected means";

  Fetch(root_handler, nullptr);
  EXPECT_EQ(sent_status, "401 Unauthorized") << "a request without a credential is refused";
  EXPECT_NE(sent_headers["WWW-Authenticate"].find("Basic"), std::string::npos)
      << "with the scheme a browser needs to prompt";
  EXPECT_NE(sent_headers["WWW-Authenticate"].find("wordclock"), std::string::npos)
      << "and the user name, which is the one field a browser cannot guess";

  /* base64("wordclock:hunter2"), which is what a browser sends. */
  Fetch(root_handler, "Basic d29yZGNsb2NrOmh1bnRlcjI=");
  EXPECT_TRUE(sent_status.empty()) << "the right credential is let through";
  EXPECT_GT(root_body.size(), 100u) << "and gets the page";

  Fetch(root_handler, "Basic d29yZGNsb2NrOmh1bnRlcjM=");
  EXPECT_EQ(sent_status, "401 Unauthorized") << "a wrong password is refused";

  // A prefix of the right credential, which is the one comparison that must not be lenient:
  // a length-blind strncmp would accept this.
  Fetch(root_handler, "Basic d29yZGNsb2NrOmh1bnRlcj");
  EXPECT_EQ(sent_status, "401 Unauthorized") << "and so is a prefix of the right one";

  Fetch(root_handler, "d29yZGNsb2NrOmh1bnRlcjI=");
  EXPECT_EQ(sent_status, "401 Unauthorized") << "a credential without the scheme is refused";

  // And the way back for a clock nobody can log into any more.
  EXPECT_TRUE(System::GetInstance().SetConsolePassword("").IsOk()) << "the password can be cleared";
  EXPECT_FALSE(System::GetInstance().IsConsoleProtected()) << "which unprotects the console";
  // None is the state asked for, as on the RP2350: clearing none is no error.
  EXPECT_TRUE(System::GetInstance().SetConsolePassword("").IsOk())
      << "and clearing none is no error";
  Fetch(root_handler, nullptr);
  EXPECT_TRUE(sent_status.empty()) << "and answers everybody again";
}

// Every route, not just the page: a console that asked for a password and then took commands
// on an unchecked socket would be a lock on the wrong door.
TEST(WebTest, GatesEveryRoute) {
  StartServer();
  EXPECT_TRUE(System::GetInstance().SetConsolePassword("hunter2").IsOk())
      << "a password can be stored";

  for (auto const& route :
       {std::make_pair("commands", commands_handler), std::make_pair("display", display_handler),
        std::make_pair("manifest", manifest_handler), std::make_pair("icon", icon192_handler),
        std::make_pair("socket handshake", socket_handler)}) {
    Fetch(route.second, nullptr);
    EXPECT_EQ(sent_status, "401 Unauthorized") << route.first;
  }

  Update.forget();
  sent_status.clear();
  httpd_req_t post{Request(HTTP_POST)};
  post.content_len = 4096u;
  update_handler(&post);
  EXPECT_EQ(sent_status, "401 Unauthorized") << "update";
  EXPECT_FALSE(Update.Begun) << "and an unauthorised update never claims the partition";

  EXPECT_TRUE(System::GetInstance().SetConsolePassword("").IsOk()) << "the password can be cleared";
}

/*
 * The network, against a store that answers as the framework's: getString() counts the
 * terminator, so an empty value reads as stored. An empty name stored as such made 13 -S -P
 * join a network with no name; RPC 33 asked for a compiled-in network only.
 */
TEST(WebTest, JoinsForgetsAndReconnectsTheStoredNetwork) {
  System& system{System::GetInstance()};
  int const reconnects{WiFi.Reconnects};

  WiFi.ReconnectAnswer = true;
  EXPECT_TRUE(system.SetNetworkCredentials("Home", "homepass").IsOk() && (WiFi.Mode == WIFI_STA) &&
              (WiFi.Joined == "Home") && (WiFi.JoinedWith == "homepass"))
      << "a stored network is joined";
  EXPECT_TRUE(system.ReconnectNetwork().IsOk() && (WiFi.Reconnects == reconnects + 1))
      << "and RPC 33 reconnects to a network entered with command 13";
  WiFi.ReconnectAnswer = false;
  EXPECT_EQ(system.ReconnectNetwork(), SystemError::kRefused)
      << "unless WiFi does not start the attempt";
  WiFi.ReconnectAnswer = true;
  EXPECT_TRUE(system.SetNetworkCredentials("OpenNet", "").IsOk() && (WiFi.Joined == "OpenNet") &&
              WiFi.JoinedWith.empty())
      << "an empty pass phrase joins an open network";

  WiFi.AccessPoint.clear();
  EXPECT_TRUE(system.SetNetworkCredentials("", "").IsOk() && !system.IsNetworkConfigured() &&
              (WiFi.Mode == WIFI_AP) && (WiFi.AccessPoint == SYSTEM_ACCESS_POINT_SSID))
      << "an empty name forgets the network and opens the access point";
  EXPECT_EQ(system.ReconnectNetwork(), SystemError::kNotConfigured)
      << "after which RPC 33 has nothing to join";
}

/*
 * Two tasks printing at once, as the firmware's and the web server's do. Every line that
 * reaches the sink is one task's line, whole: without the lock the two ran together.
 */
TEST(WebTest, KeepsLinesFromTwoTasksWhole) {
  static std::vector<std::string> sunk;
  static std::mutex sunk_mutex;
  WordclockSerial& port{WordclockSerial::GetInstance()};
  constexpr int kLines{200};

  sunk.clear();
  port.SetLineSink([](char const* line) {
    std::scoped_lock const lock(sunk_mutex);
    sunk.emplace_back(line);
  });
  std::string const as(40u, 'a');
  std::string const bs(40u, 'b');
  std::thread first([&] {
    for (int line{0}; line < kLines; line++) {
      port.println(as.c_str());
    }
  });
  std::thread second([&] {
    for (int line{0}; line < kLines; line++) {
      port.println(bs.c_str());
    }
  });
  first.join();
  second.join();
  port.SetLineSink(nullptr);

  bool const whole{std::all_of(sunk.begin(), sunk.end(), [&](std::string const& line) {
    return (line == as) || (line == bs);
  })};
  EXPECT_TRUE((sunk.size() == 2u * kLines) && whole)
      << "lines printed from two tasks at once stay whole";
}
