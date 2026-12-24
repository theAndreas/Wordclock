// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * Drives the registered handlers the way the server reaches them - through the registration
 * call - so WebInterface's own wiring is covered rather than bypassed.
 *
 * One thing this can no longer ask, and the ESP32's version can: which client a frame went
 * to. On the target that accounting has moved out of our code and into the socket, so what
 * is left to check here is what the backend still decides - whether a frame is sent at all
 * and when - rather than who received it.
 */
#include <ESPAsyncWebServer.h>
#include <LEAmDNS.h>
// The two the update path leaves its evidence in: the image is a file, and the command page
// is what the loader would read on the next boot.
#include <LittleFS.h>
#include <PicoOTA.h>
#include <WiFi.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "Arduino.h"
#include "Communication.h"
#include "Pixels.h"
#include "System.h"
#include "SystemError.h"
#include "WebFrontend.h"
#include "WebInterface.h"
#include "WordclockSerial.h"
#include "utl/charconv_error.h"
#include "utl/span.h"
#include "utl/status.h"
#include "utl/string_view.h"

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

/*
 * Runs one route and hands back what it produced. The request owns its response, so it
 * outlives neither - hence the copy out.
 * Whether the next Fetch() arrives with a credential the library would accept. The library
 * does the comparing on the target, so what a case here decides is its answer.
 */
static bool request_authorised = true;
static bool authentication_was_requested = false;

static std::string Fetch(char const* route, std::string* content_encoding = nullptr) {
  AsyncWebServerRequest request;
  request.Authorised = request_authorised;
  auto const found = webStubState().Routes.find(route);

  if (found == webStubState().Routes.end()) {
    return "";
  }

  found->second(&request);

  authentication_was_requested = request.AuthenticationRequested;

  if (request.Response == nullptr) {
    return "";
  }
  if (content_encoding != nullptr) {
    auto const header = request.Response->Headers.find("Content-Encoding");
    *content_encoding = (header == request.Response->Headers.end()) ? "" : header->second;
  }
  return request.Response->Body;
}

/*
 * An upload, in the order the library performs one: the body arrives in chunks through the
 * body handler, and only when it is through does the request handler answer. A test that
 * called the request handler alone would be testing the answer and not the update.
 *
 * Chunked on purpose, and at a size that leaves a remainder, because the handler's arithmetic
 * is what decides when an image is complete.
 */
struct UploadOutcome {
  int code{0};
  std::string body;
};

static UploadOutcome Post(char const* route, std::string const& content, size_t announced,
                          size_t chunk_size = 300u) {
  AsyncWebServerRequest request;
  request.Authorised = request_authorised;

  auto const body = webStubState().BodyRoutes.find(route);
  auto const handler = webStubState().Routes.find(route);

  if ((body == webStubState().BodyRoutes.end()) || (handler == webStubState().Routes.end())) {
    return {};
  }

  for (size_t index = 0u; index < content.size(); index += chunk_size) {
    size_t const length = std::min(chunk_size, content.size() - index);
    auto const begin = content.begin() + static_cast<std::ptrdiff_t>(index);
    std::vector<uint8_t> chunk(begin, begin + static_cast<std::ptrdiff_t>(length));
    body->second(&request, chunk.data(), length, index, announced);
  }
  handler->second(&request);

  authentication_was_requested = request.AuthenticationRequested;
  if (request.Response == nullptr) {
    return {};
  }
  return {request.Response->Code, request.Response->Body};
}

/* One text frame into the socket, the way the library reports one. */
static void SendFrame(std::string const& payload, bool final = true) {
  AwsFrameInfo info{};
  info.final = final;
  info.index = 0u;
  info.len = payload.size();
  info.opcode = WS_TEXT;

  std::vector<uint8_t> bytes(payload.begin(), payload.end());
  webStubState().SocketHandler(nullptr, nullptr, WS_EVT_DATA, &info,
                               bytes.empty() ? nullptr : bytes.data(), bytes.size());
}

namespace {

/*
 * The server as a clock starts it: every route registered, no console password, and every
 * request carrying a credential the library accepts. Begin() registers its routes again on
 * every call, so each case starts it.
 */
void StartServer() {
  request_authorised = true;
  EXPECT_TRUE(WebInterface::GetInstance().Begin().IsOk())
      << "the server starts and registers its handlers";
  // Only a password that is there is cleared, so that a case on a clock that never had one reads
  // the store as it ships.
  if (System::GetInstance().IsConsoleProtected()) {
    EXPECT_TRUE(System::GetInstance().SetConsolePassword("").IsOk())
        << "and the console has no password";
  }
}

// A client, by the handshake - an event here rather than a GET to answer.
void Connect() {
  webStubState().SocketHandler(nullptr, nullptr, WS_EVT_CONNECT, nullptr, nullptr, 0u);
  webStubState().ClientCount = 1u;
}

// The answer to a command frame from the client, read off what went out over the socket.
bool IsAnswered(std::string const& frame, char const* answer) {
  webStubState().Text.clear();
  SendFrame(frame);

  Communication& communication{Communication::GetInstance()};
  communication.Task();
  communication.Task();
  return std::any_of(
      webStubState().Text.begin(), webStubState().Text.end(),
      [answer](std::string const& line) { return line.find(answer) != std::string::npos; });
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
  webStubState().Binary.clear();
}

// An image of no particular content: what is checked is where it goes, not what it holds.
std::string const kImage(2000u, '\xa5');

}  // namespace

TEST(WebTest, RegistersEveryRoute) {
  StartServer();

  EXPECT_TRUE(webStubState().Listening) << "and it is listening";
  /*
   * "/" is the panel and the console has its own route, so both have to be there: a missing
   * registration would answer 404 on the page everything the panel does not cover goes
   * through.
   */
  EXPECT_EQ(webStubState().Routes.count("/console"), 1u) << "the console has a route of its own";
  EXPECT_TRUE((webStubState().SocketHandler != nullptr) &&
              (webStubState().Routes.count("/") == 1u) &&
              (webStubState().Routes.count("/commands") == 1u) &&
              (webStubState().Routes.count("/display") == 1u))
      << "all four handlers were registered";
  EXPECT_TRUE((webStubState().Routes.count("/manifest.webmanifest") == 1u) &&
              (webStubState().Routes.count("/icon-192.png") == 1u) &&
              (webStubState().Routes.count("/icon-512.png") == 1u))
      << "and the three the home screen needs with them";
  EXPECT_EQ(webStubState().Routes.count("/update"), 1u) << "and the update route";
  // The body handler is the half that matters: without it the image would arrive nowhere
  // and the request handler would answer about an upload that never happened.
  EXPECT_EQ(webStubState().BodyRoutes.count("/update"), 1u)
      << "with the body handler the image arrives through";
}

// Both pages: gzipped, announced as such, and not the same bytes - a swapped pair of pointers
// would pass every other check here.
TEST(WebTest, ServesTwoGzippedPages) {
  StartServer();

  std::string encoding;
  std::string const page{Fetch("/", &encoding)};
  EXPECT_EQ(encoding, "gzip") << "the page is announced as gzip";
  EXPECT_TRUE((page.size() > 100u) && (static_cast<unsigned char>(page[0]) == 0x1fu) &&
              (static_cast<unsigned char>(page[1]) == 0x8bu))
      << "the page really is a gzip stream";

  std::string const console{Fetch("/console", &encoding)};
  EXPECT_EQ(encoding, "gzip") << "the console is announced as gzip";
  EXPECT_TRUE((console.size() > 100u) && (console != page))
      << "and is a different page from the panel";
}

// The manifest and the icons, which nothing on the clock reads and a browser does.
TEST(WebTest, ServesTheManifestAndTheIcons) {
  StartServer();

  std::string encoding;
  std::string const manifest{Fetch("/manifest.webmanifest", &encoding)};
  EXPECT_TRUE(encoding.empty()) << "the manifest is sent as it is, not gzipped";
  EXPECT_TRUE(IsBalancedJson(manifest)) << "and is well formed JSON";
  EXPECT_NE(manifest.find("standalone"), std::string::npos)
      << "it asks to start without an address bar";
  EXPECT_TRUE((manifest.find("icon-192.png") != std::string::npos) &&
              (manifest.find("icon-512.png") != std::string::npos))
      << "it names both icons";
  // Relative, because the clock answers on whatever address it was given: an absolute
  // start_url baked in here would send an installed console to a different clock.
  EXPECT_NE(manifest.find("\"start_url\": \".\""), std::string::npos)
      << "and starts at a relative URL";

  std::string const small_icon{Fetch("/icon-192.png", &encoding)};
  EXPECT_TRUE(encoding.empty()) << "an icon is not gzipped either, a PNG being deflated already";
  EXPECT_TRUE((small_icon.size() > 500u) && (small_icon.compare(1u, 3u, "PNG") == 0))
      << "and really is a PNG";
  std::string const large_icon{Fetch("/icon-512.png")};
  EXPECT_TRUE((large_icon.size() > small_icon.size()) && (large_icon.compare(1u, 3u, "PNG") == 0))
      << "the large icon is a PNG too, and the larger of the two";
}

/*
 * The update. This board has no second app partition, so an update is a file plus a command
 * page that the loader at the front of the image reads on the next boot. Which makes the
 * interesting question not "did it answer 200" but *what it left on the filesystem* - because
 * that, and only that, is what the next boot acts on.
 *
 * Only the image is swept away between the steps, never the whole store: the console password
 * is a file in this same filesystem, and a step that cleared it would unprotect the console
 * and then pass for the wrong reason - which is what the first version of the authorisation
 * case did.
 *
 * One case, and the failing steps first, which is not cosmetic either. A restart that has been
 * asked for cannot be unasked - the flag is one-way, because on the target the call that reads
 * it does not return - so "no restart was asked for" can only be checked before anything has
 * asked for one. No other case uploads an image that is taken.
 */
TEST(WebTest, InstallsOnlyACompleteImage) {
  StartServer();

  littleFsStore().erase("/firmware.bin");
  picoOTA = PicoOtaStub{};
  UploadOutcome update{Post("/update", kImage.substr(0u, 900u), kImage.size())};
  EXPECT_TRUE((update.code == 400) && (update.body.find("stopped before") != std::string::npos))
      << "an upload that stops short is refused, and says that is what happened";
  EXPECT_TRUE(picoOTA.Committed.empty()) << "and nothing was handed to the loader";
  EXPECT_EQ(littleFsStore().count("/firmware.bin"), 0u) << "and leaves no image behind either";
  System::GetInstance().PerformPendingRestart();
  EXPECT_FALSE(rp2040.Restarted) << "and the clock is left running what it has";

  /*
   * An image that does not fit is refused before the first byte is written, so it cannot fill
   * the filesystem the settings live in. 64 KB is what this board's filesystem was before it
   * had to hold an image.
   */
  littleFsStore().erase("/firmware.bin");
  picoOTA = PicoOtaStub{};
  LittleFS.Total = 64u * 1024u;
  update = Post("/update", kImage, 200u * 1024u);
  EXPECT_TRUE((update.code == 400) && (update.body.find("does not fit") != std::string::npos))
      << "an image larger than the filesystem is refused, and says so";
  EXPECT_EQ(littleFsStore().count("/firmware.bin"), 0u) << "and never reaches the filesystem";
  System::GetInstance().PerformPendingRestart();
  EXPECT_FALSE(rp2040.Restarted) << "and asks for no restart";
  LittleFS.Total = 1024u * 1024u;

  // A command page that will not write is a failed update, and it takes the image with it:
  // what is on the filesystem after a failure is a file nobody will read.
  littleFsStore().erase("/firmware.bin");
  picoOTA = PicoOtaStub{};
  picoOTA.CommitSucceeds = false;
  update = Post("/update", kImage, kImage.size());
  EXPECT_EQ(update.code, 400) << "a command page that will not write is a failed update";
  EXPECT_EQ(littleFsStore().count("/firmware.bin"), 0u)
      << "and the image is taken off the filesystem";
  picoOTA = PicoOtaStub{};

  // A POST that carries nothing never reaches the body handler at all, which is its own
  // case and not an empty success.
  littleFsStore().erase("/firmware.bin");
  std::string const nothing{Fetch("/update")};
  EXPECT_NE(nothing.find("\"ok\":false"), std::string::npos) << "a POST with no body is refused";
  EXPECT_TRUE(IsBalancedJson(nothing)) << "and the answer is well formed JSON";

  /* And the one that works, last for the reason above. */
  littleFsStore().erase("/firmware.bin");
  picoOTA = PicoOtaStub{};
  update = Post("/update", kImage, kImage.size());
  EXPECT_TRUE((update.code == 200) && (update.body.find("\"ok\":true") != std::string::npos))
      << "a complete image is accepted";
  EXPECT_TRUE((littleFsStore().count("/firmware.bin") == 1u) &&
              (littleFsStore()["/firmware.bin"] == kImage))
      << "and is on the filesystem, byte for byte";
  EXPECT_EQ(picoOTA.Committed, "/firmware.bin") << "the loader was told which file to install";
  // Asked for and not taken: a controller that restarted inside the handler would send the
  // browser nothing, which reads as a failed update. The application's tick carries it.
  EXPECT_FALSE(rp2040.Restarted) << "the handler does not restart the controller itself";
  System::GetInstance().PerformPendingRestart();
  EXPECT_TRUE(rp2040.Restarted) << "but the tick after it does";
}

// The catalog, generated from the real table.
TEST(WebTest, ServesTheCatalog) {
  StartServer();

  std::string const catalog{Fetch("/commands")};
  EXPECT_TRUE(!catalog.empty() && (catalog.front() == '[') && (catalog.back() == ']'))
      << "the catalog is a JSON array";
  EXPECT_TRUE(IsBalancedJson(catalog)) << "its brackets and strings are balanced";
  EXPECT_NE(catalog.find("\"number\":3"), std::string::npos)
      << "it carries the display brightness command";
  EXPECT_NE(catalog.find("\"short\":\"B\""), std::string::npos)
      << "it carries an option short name";
  EXPECT_NE(catalog.find("\"max\":255"), std::string::npos) << "it carries the ranges";
  EXPECT_NE(catalog.find("\"values\":["), std::string::npos)
      << "it carries named values for the enumerations";
  // Without this the page would offer the status fields as inputs, and a value typed
  // into one of them would come back as "parameter unknown".
  EXPECT_NE(catalog.find("\"readonly\":true"), std::string::npos)
      << "it marks the fields that only appear in answers";
}

// The panel description: shape and letters, the letters as UTF-8.
TEST(WebTest, DescribesThePanel) {
  StartServer();

  std::string const panel{Fetch("/display")};
  EXPECT_TRUE(IsBalancedJson(panel)) << "the display description is well formed";
  EXPECT_NE(panel.find("\"columns\":11"), std::string::npos) << "it carries the column count";
  EXPECT_NE(panel.find("\"rows\":10"), std::string::npos) << "it carries the row count";
  EXPECT_NE(panel.find("ESKISTLF"), std::string::npos) << "it carries the letters";
  // U with an umlaut is 0xDC in the firmware's table and has to arrive as two UTF-8 bytes;
  // the raw byte would make the whole document invalid.
  EXPECT_NE(panel.find("\xc3\x9c"), std::string::npos) << "the umlauts arrive as UTF-8";
  EXPECT_EQ(panel.find("\xdc"), std::string::npos) << "no raw Latin-1 byte escapes into the JSON";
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

  webStubState().Text.clear();
  WebInterface::GetInstance().BroadcastLine(
      "T=Gl\xFC"
      "ck");
  EXPECT_FALSE(webStubState().Text.empty()) << "an answer with an umlaut is sent at all";
  EXPECT_TRUE(!webStubState().Text.empty() && (webStubState().Text.back() == "T=Gl\xC3\xBC"
                                                                             "ck"))
      << "a Latin-1 byte in an answer leaves as UTF-8";
  EXPECT_TRUE(!webStubState().Text.empty() &&
              (webStubState().Text.back().find('\xFC') == std::string::npos))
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
  EXPECT_TRUE(webStubState().Binary.empty()) << "a display that never changed sends no frame";

  pixels.SetPixel(0u, 10u, 20u, 30u);
  RunIntervals(3u);
  ASSERT_EQ(webStubState().Binary.size(), 1u) << "a change is sent once and not repeated";

  std::string const& frame{webStubState().Binary[0]};
  auto const* bytes{reinterpret_cast<unsigned char const*>(frame.data())};
  EXPECT_EQ(frame.size(), 110u * 3u) << "the frame is 110 * 3 bytes";
  EXPECT_TRUE((bytes[0] == 20u) && (bytes[1] == 10u) && (bytes[2] == 30u))
      << "the frame carries green, red, blue like the strip";

  webStubState().Binary.clear();
  pixels.DisablePixels();
  RunIntervals(1u);
  bool const browser_dark{!webStubState().Binary.empty() &&
                          std::all_of(webStubState().Binary[0].begin(),
                                      webStubState().Binary[0].end(),
                                      [](char value) { return value == 0; })};
  EXPECT_TRUE(browser_dark) << "disabling the display also blanks the browser frame";

  webStubState().Binary.clear();
  pixels.EnablePixels();
  RunIntervals(1u);
  EXPECT_TRUE(!webStubState().Binary.empty() &&
              (static_cast<unsigned char>(webStubState().Binary[0][0]) == 20u) &&
              (static_cast<unsigned char>(webStubState().Binary[0][1]) == 10u) &&
              (static_cast<unsigned char>(webStubState().Binary[0][2]) == 30u))
      << "enabling the display restores the browser frame";
}

/*
 * A client arriving between two changes still has to be shown the panel. Who it goes to is
 * the socket's business here, so what is checked is that a frame goes out at all on an
 * unchanged display - which is the decision that is still ours.
 */
TEST(WebTest, ShowsAClientThatArrivesTheStandingDisplay) {
  WebInterface& web{WebInterface::GetInstance()};

  StartServer();
  Connect();
  DrainFrames();

  web.OnClientOpened();
  RunIntervals(1u);
  EXPECT_EQ(webStubState().Binary.size(), 1u)
      << "a client that arrives is shown the standing display";

  /* Nothing changed and nobody new arrived, so the next interval is silent again. */
  webStubState().Binary.clear();
  RunIntervals(2u);
  EXPECT_TRUE(webStubState().Binary.empty()) << "and the intervals after it stay quiet";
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
  EXPECT_EQ(webStubState().Binary.size(), 4u)
      << "a display changing every tick still sends one per interval";
}

// Nothing to send to, so nothing is gathered - the check the client count exists for.
TEST(WebTest, BuildsNoFrameWithNobodyWatching) {
  StartServer();
  Connect();
  DrainFrames();

  webStubState().ClientCount = 0u;
  Pixels::GetInstance().SetPixel(2u, 5u, 5u, 5u);
  RunIntervals(2u);
  EXPECT_TRUE(webStubState().Binary.empty()) << "with nobody watching, no frame is built at all";
  webStubState().ClientCount = 1u;
}

/*
 * An oversized frame must be refused whole rather than truncated into the parser, and a split
 * one dropped rather than reassembled. Both would put half a command in front of it.
 */
TEST(WebTest, RefusesAnOversizedOrSplitFrame) {
  Communication& communication{Communication::GetInstance()};

  StartServer();
  Connect();

  webStubState().Text.clear();
  SendFrame(std::string(WEB_FRONTEND_MAX_FRAME_LENGTH + 10u, 'x'));
  communication.Task();
  communication.Task();
  EXPECT_TRUE(webStubState().Text.empty()) << "an oversized frame is refused";

  SendFrame("3 -B7", false);
  communication.Task();
  communication.Task();
  EXPECT_TRUE(webStubState().Text.empty()) << "and so is a split one";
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

  std::string const waiting(WordclockSerial::GetInjectCapacity() - 5u, 'w');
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
 * The console password. The gate, and only the gate: the credential itself is compared by the
 * server library on the target, so what a host can check is who is asked and what happens when
 * the answer is no. Base64 over plain http is not encryption either way, and this backend's
 * notes say so.
 */
TEST(WebTest, AnswersEverybodyWithNoPassword) {
  StartServer();

  EXPECT_FALSE(System::GetInstance().IsConsoleProtected())
      << "a clock with no password is not protected";
  char none[16]{};
  EXPECT_EQ(System::GetInstance().GetConsolePassword(none), SystemError::kNotFound)
      << "and has none to hand out";
  request_authorised = false;
  EXPECT_FALSE(Fetch("/display").empty()) << "and answers a request that carries no credential";
  request_authorised = true;
}

/*
 * A write that stops short used to leave its part as the password, one nobody had chosen; and
 * a capacity of 0 used to write the terminator anyway and read without a bound.
 */
TEST(WebTest, KeepsThePasswordAWriteCouldNotReplace) {
  StartServer();
  EXPECT_TRUE(System::GetInstance().SetConsolePassword("hunter2").IsOk())
      << "a password can be stored";
  EXPECT_TRUE(System::GetInstance().IsConsoleProtected()) << "which is what protected means";

  littleFsWriteBudget() = 3u;
  EXPECT_EQ(System::GetInstance().SetConsolePassword("swordfish"), SystemError::kNotStored)
      << "a password whose write stops short is refused";
  littleFsWriteBudget() = static_cast<size_t>(-1);
  char kept[16]{};
  EXPECT_TRUE(System::GetInstance().GetConsolePassword(kept).IsOk() &&
              (std::strcmp(kept, "hunter2") == 0))
      << "and the password before it stays";
  EXPECT_EQ(littleFsStore().count("/wc-network/console-pass.new"), 0u)
      << "and nothing is left beside it";
  char untouched[1]{'x'};
  EXPECT_TRUE((System::GetInstance().GetConsolePassword(utl::span<char>{untouched, 0u}) ==
               SystemError::kInvalidString) &&
              (untouched[0] == 'x'))
      << "an empty buffer is refused, and left alone";

  EXPECT_TRUE(System::GetInstance().SetConsolePassword("").IsOk()) << "the password can be cleared";
}

TEST(WebTest, GatesEveryRoute) {
  StartServer();
  EXPECT_TRUE(System::GetInstance().SetConsolePassword("hunter2").IsOk())
      << "a password can be stored";
  request_authorised = false;

  for (char const* route : {"/", "/console", "/commands", "/display", "/manifest.webmanifest",
                            "/icon-192.png", "/update"}) {
    authentication_was_requested = false;
    std::string const body{Fetch(route)};
    EXPECT_TRUE(body.empty() && authentication_was_requested) << route;
  }

  /*
   * The update again, through the path an image really takes: the body arrives before the
   * request handler runs, so a check that sat only in the handler would have let an
   * unauthorised upload write the filesystem first and refuse afterwards. No restart is asked
   * about: what this is about is that the filesystem was never touched by a request that had
   * no business writing it.
   */
  littleFsStore().erase("/firmware.bin");
  picoOTA = PicoOtaStub{};
  UploadOutcome const unauthorised{Post("/update", kImage, kImage.size())};
  EXPECT_TRUE((unauthorised.body.find("\"ok\":false") != std::string::npos) ||
              unauthorised.body.empty())
      << "an unauthorised upload is not accepted";
  EXPECT_EQ(littleFsStore().count("/firmware.bin"), 0u) << "and never reaches the filesystem";
  EXPECT_TRUE(picoOTA.Committed.empty()) << "and nothing was handed to the loader";

  request_authorised = true;
  EXPECT_FALSE(Fetch("/display").empty()) << "the right credential is let through";

  /* And the way back for a clock nobody can log into any more. */
  EXPECT_TRUE(System::GetInstance().SetConsolePassword("").IsOk()) << "the password can be cleared";
  EXPECT_FALSE(System::GetInstance().IsConsoleProtected()) << "which unprotects the console";
  request_authorised = false;
  EXPECT_FALSE(Fetch("/display").empty()) << "and answers everybody again";
  request_authorised = true;
}

/*
 * The same way back over the command line, command 16 - and the password it takes ends where
 * the next option begins. It used to run to the end of the line.
 */
TEST(WebTest, TakesTheCommandLinePasswordUpToTheNextOption) {
  auto run{[](char const* line) {
    WordclockSerial::GetInstance().Inject(line);
    for (int tick{0}; tick < 8; tick++) {
      Communication::GetInstance().Task();
    }
  }};
  char password[SYSTEM_PASSWORD_STRING_LENGTH]{};

  StartServer();
  run("16 -Psecret -A1\n");
  EXPECT_TRUE(System::GetInstance().GetConsolePassword(password).IsOk() &&
              (strcmp(password, "secret") == 0))
      << "a password is taken up to the next option";
  run("16\n");
  EXPECT_TRUE(System::GetInstance().IsConsoleProtected()) << "and command 16 alone leaves it alone";
  run("16 -P\n");
  EXPECT_FALSE(System::GetInstance().IsConsoleProtected()) << "while an empty -P clears it";
}

/*
 * The password at the web socket's handshake, as at every route. Without it, a client that
 * opened /ws directly sent any command it liked - `16 -P` among them, which clears the
 * password. The check sends nothing of its own: the library answers a refusal with 401.
 */
TEST(WebTest, GatesTheSocketHandshake) {
  StartServer();

  AwsHandshakeHandler const& handshake{webStubState().SocketHandshake};
  EXPECT_TRUE(static_cast<bool>(handshake)) << "the web socket checks its handshake";
  EXPECT_TRUE(System::GetInstance().SetConsolePassword("secret").IsOk())
      << "a console password is set";

  AsyncWebServerRequest refused;
  refused.Authorised = false;
  EXPECT_TRUE(handshake && !handshake(&refused) && !refused.AuthenticationRequested)
      << "a handshake without the password is refused, and the library left to answer it";
  AsyncWebServerRequest accepted;
  accepted.Authorised = true;
  EXPECT_TRUE(handshake && handshake(&accepted)) << "and one with it is taken";

  EXPECT_TRUE(System::GetInstance().SetConsolePassword("").IsOk()) << "the password is cleared";
  EXPECT_TRUE(handshake && handshake(&refused)) << "after which any handshake is taken";
}

/*
 * The access point is not a joined network, though arduino-pico's WiFi.status() answers
 * WL_CONNECTED for it: taken for one, a clock that came up in its access point never started
 * the time servers once a network was entered.
 */
TEST(WebTest, TakesNoAccessPointForAJoinedNetwork) {
  System& system{System::GetInstance()};
  char address[64]{};

  EXPECT_TRUE(system.SetNetworkCredentials("", "").IsOk() && (WiFi.Mode == WIFI_AP))
      << "with no network the access point opens";
  WiFi.Status = WL_CONNECTED;
  EXPECT_TRUE(!system.IsNetworkJoined() &&
              (system.GetNetworkAddress(address) == SystemError::kNotJoined))
      << "and the clock does not take it for a joined network";
  EXPECT_TRUE(system.SetNetworkCredentials("Home", "homepass").IsOk() && (WiFi.Mode == WIFI_STA) &&
              system.IsNetworkJoined())
      << "a network entered then is joined";

  // The signal strength fills its buffer at -128 dBm; a number longer than that is refused.
  char quality[System::kLinkQualityStringLength]{'x'};
  WiFi.Rssi = -128;
  EXPECT_TRUE(system.GetLinkQuality(quality).IsOk() && (strcmp(quality, "-128") == 0))
      << "the signal strength is written whole";
  WiFi.Rssi = -10000;
  EXPECT_TRUE((system.GetLinkQuality(quality) == utl::CharconvError::kValueTooLarge) &&
              (quality[0] == '\0'))
      << "and one too long for the buffer is refused, leaving it empty";
  WiFi.Rssi = 0;

  // A stored open network keeps its empty pass phrase; the compiled-in one replaced it.
  EXPECT_TRUE(system.SetNetworkCredentials("Cafe", "").IsOk() && (WiFi.Joined == "Cafe") &&
              WiFi.JoinedWith.empty())
      << "an open network is joined without the compiled-in pass phrase";
  WiFi.Status = WL_IDLE_STATUS;
  EXPECT_TRUE(system.SetNetworkCredentials("", "").IsOk()) << "and the network is forgotten";
}

/*
 * A refused update is printed from the tick, a line of its own: the server's callbacks run in
 * an interrupt, and a line printed there landed inside the one loop() was printing.
 */
TEST(WebTest, PrintsARefusedUpdateFromTheTick) {
  static std::vector<std::string> lines;

  StartServer();
  /*
   * A refusal another case left is printed first, before the sink below: one report waits for
   * the tick, and a refusal arriving behind it is dropped, so this case's own would otherwise not
   * be the line it reads.
   */
  WebInterface::GetInstance().BroadcastFrame();
  lines.clear();
  WordclockSerial::GetInstance().SetLineSink([](char const* line) { lines.emplace_back(line); });

  littleFsStore().erase("/firmware.bin");
  picoOTA = PicoOtaStub{};
  static_cast<void>(Post("/update", kImage.substr(0u, 900u), kImage.size()));
  EXPECT_TRUE(lines.empty()) << "a refused update prints nothing from the server's callback";
  WebInterface::GetInstance().BroadcastFrame();
  EXPECT_TRUE((lines.size() == 1u) && (lines[0].find("update refused") != std::string::npos))
      << "and its line comes on the next tick, whole";
  WordclockSerial::GetInstance().SetLineSink(nullptr);
}
