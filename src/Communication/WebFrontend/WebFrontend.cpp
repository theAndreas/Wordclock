// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The half of the web front end that is not a server.
 */

#include "WebFrontend.h"

#if WEB_FRONTEND_SUPPORT

#include <algorithm>

#include "Communication.h"
#include "Communication/message_catalog.h"
#include "Display/display_characters.h"
#include "Pixel.h"
#include "Pixels.h"
/*
 * The build generates this from web/. Included here and nowhere else: its arrays have
 * internal linkage, so every further includer would be a second copy of both pages in
 * flash.
 */
#include "WebPage.h"
#include "WordclockSerial.h"
#include "utl/array.h"
#include "utl/bit.h"
#include "utl/charconv.h"
#include "utl/limits.h"
#include "utl/reference_wrapper.h"
#include "utl/result.h"
#include "utl/span.h"
#include "utl/status.h"
#include "utl/string_view.h"

namespace {
using Utf8Bits = utl::Bit<uint8_t>;  // The bits of a byte of UTF-8 or Latin-1.

/*
 * The bytes of UTF-8, RFC 3629: below 0x80 a byte is ASCII and stands alone; the lead of a longer
 * sequence says its length in its high bits, and every byte after it carries 10 in its top two
 * and six bits of the code below them.
 */
constexpr uint8_t kAsciiEnd{0x80u};
constexpr uint8_t kContinuationMask{0xC0u};
constexpr uint8_t kContinuationMark{0x80u};
constexpr uint8_t kContinuationPayloadMask{0x3Fu};
constexpr uint8_t kContinuationPayloadBits{6u};
constexpr uint8_t kLeadOfTwoMask{0xE0u};
constexpr uint8_t kLeadOfTwoMark{0xC0u};
constexpr uint8_t kLeadOfThreeMask{0xF0u};
constexpr uint8_t kLeadOfThreeMark{0xE0u};
constexpr uint8_t kLeadOfFourMask{0xF8u};
constexpr uint8_t kLeadOfFourMark{0xF0u};
// The two bits of a Latin-1 code above the six its continuation carries.
constexpr uint8_t kLatin1LeadPayloadMask{0x03u};

/*
 * One Latin-1 byte as UTF-8, into Target, answering how many bytes that took. The whole of
 * Latin-1 widens by this one rule, so no table is needed: below 0x80 a byte is itself, and
 * above it becomes two.
 *
 * Both ways out of here need it, for different reasons. The letters served by /display are
 * Latin-1 because the table holds one byte per letter, and JSON is UTF-8 - a raw 0xDC there
 * makes the whole document invalid rather than one letter wrong.
 *
 * An answer line needs it for a harder reason: it leaves as a web socket *text* frame, and
 * RFC 6455 requires those to be valid UTF-8. A raw 0xF6 in one does not draw a wrong
 * character, it makes the browser close the connection. That is reachable rather than
 * theoretical - command 8 answers with the overlay text it was given, and an umlaut in that
 * text is exactly what the font tables carry umlauts for.
 */
uint8_t ToUtf8(uint8_t latin1, utl::span<char> target) {
  if (latin1 < kAsciiEnd) {
    target[0u] = static_cast<char>(latin1);
    return 1u;
  }
  target[0u] = static_cast<char>(
      Utf8Bits::Combine(kLeadOfTwoMark, Utf8Bits::ShiftDown(latin1, kContinuationPayloadBits)));
  target[1u] = static_cast<char>(Utf8Bits::Combine(
      kContinuationMark, Utf8Bits::ReadBitGroup(latin1, kContinuationPayloadMask)));
  return 2u;
}

/*
 * What stands in for a character Latin-1 has no byte for. A question mark rather than nothing,
 * so a text with a euro sign in it scrolls by with a visible gap where the sign was meant to be,
 * instead of quietly running the words on either side together.
 */
constexpr char kUnrepresentable{'?'};

constexpr bool IsUtf8Continuation(uint8_t value) {
  return Utf8Bits::ReadBitGroup(value, kContinuationMask) == kContinuationMark;
}

// The bytes the sequence that `lead` starts takes. A byte that starts none - a continuation on
// its own, or 0xF8 and above - is a sequence of one, so it is replaced rather than resynced past.
constexpr uint8_t ToUtf8SequenceLength(uint8_t lead) {
  if (Utf8Bits::ReadBitGroup(lead, kLeadOfTwoMask) == kLeadOfTwoMark) {
    return 2u;
  }
  if (Utf8Bits::ReadBitGroup(lead, kLeadOfThreeMask) == kLeadOfThreeMark) {
    return 3u;
  }
  if (Utf8Bits::ReadBitGroup(lead, kLeadOfFourMask) == kLeadOfFourMark) {
    return 4u;
  }
  return 1u;
}

// Latin-1 ends at U+00FF, whose UTF-8 sequences are exactly the two-byte ones led by 0xC2 and
// 0xC3. 0xC0 and 0xC1 lead two bytes too, but only as an overlong form of ASCII.
constexpr uint8_t kLatin1FirstLead{0xC2u};
constexpr uint8_t kLatin1LastLead{0xC3u};
constexpr bool IsLatin1Lead(uint8_t lead) {
  return (lead == kLatin1FirstLead) || (lead == kLatin1LastLead);
}

// The bytes of `sequence` as one Latin-1 byte, or kUnrepresentable.
constexpr char ToLatin1Character(utl::string_view sequence) {
  uint8_t const lead{static_cast<uint8_t>(sequence[0u])};

  if (lead < kAsciiEnd) {
    return static_cast<char>(lead);
  }
  if (IsLatin1Lead(lead) && (sequence.size() == 2u)) {
    return static_cast<char>(Utf8Bits::Combine(
        Utf8Bits::ShiftUp(Utf8Bits::ReadBitGroup(lead, kLatin1LeadPayloadMask),
                          kContinuationPayloadBits),
        Utf8Bits::ReadBitGroup(static_cast<uint8_t>(sequence[1u]), kContinuationPayloadMask)));
  }
  return kUnrepresentable;
}

/*
 * A web socket text frame, UTF-8, narrowed into `target` in the firmware's Latin-1, answering
 * how many bytes that took. It never takes more than the length of `utf8`, since no character
 * gets longer.
 *
 * The inverse of ToUtf8(), and needed for the same reason from the other side: RFC 6455 makes a
 * text frame UTF-8, so a u with an umlaut arrives from a browser as 0xC3 0xBC. Taken as it was, the
 * text overlay stored those two bytes, the font has a glyph for neither, and the answer widened
 * each of them once more on the way back - so every save from the page doubled the damage.
 *
 * Narrowed here and not in the port: the serial line is Latin-1 by definition, and whether a
 * pair such as 0xC3 0xBC on it is one UTF-8 letter or two Latin-1 ones would be a guess. A
 * frame is UTF-8 by the protocol.
 *
 * A malformed sequence is not refused: it takes the bytes it claims as far as they are
 * continuations, and stands for one kUnrepresentable, so a frame never loses its terminator
 * or the command in front of the text to a stray byte.
 */
size_t ToLatin1(utl::string_view utf8, utl::span<char> target) {
  size_t used{0u};
  size_t index{0u};

  while (index < utf8.size()) {
    uint8_t const sequence_length{ToUtf8SequenceLength(static_cast<uint8_t>(utf8[index]))};
    size_t taken{1u};

    while ((taken < sequence_length) && ((index + taken) < utf8.size()) &&
           IsUtf8Continuation(static_cast<uint8_t>(utf8[index + taken]))) {
      taken++;
    }

    target[used] = ToLatin1Character(utl::string_view{&utf8[index], taken});
    used++;
    index += taken;
  }
  return used;
}

/*
 * Collects a document in a small buffer and hands it to the body in chunks, so neither the
 * whole thing nor any allocation is needed to serve it.
 *
 * The buffer is kept even for a backend whose body is pulled from rather than pushed to,
 * which is the one behaviour this file changed on its way out of the two backends: the
 * RP2350's writer used to hand its response stream one character at a time, on the argument
 * that a library building everything out of String would not notice a buffer of ours. True,
 * but it cuts both ways - the stream does not notice 256 bytes arriving at once either, and
 * one writer that behaves the same on both is worth more than a saved memcpy.
 */
class ChunkWriter {
 private:
  static constexpr size_t kCapacity{256u};

  utl::reference_wrapper<WebResponseBody> body_;
  utl::array<char, kCapacity> buffer_{};
  size_t used_{0u};

  void Flush() {
    if (used_ == 0u) {
      return;
    }

    body_.get().Write(utl::string_view{buffer_.data(), used_});
    used_ = 0u;
  }

 public:
  explicit ChunkWriter(WebResponseBody& body) : body_{body} {}

  void Put(char character) {
    if (used_ == kCapacity) {
      Flush();
    }

    buffer_[used_++] = character;
  }

  void Put(char const* text) {
    if (text == nullptr) {
      return;
    }

    for (char const character : utl::string_view{text}) {
      Put(character);
    }
  }

  void PutNumber(uint16_t number) {
    // The most digits a uint16_t has.
    static constexpr size_t kDigitsCapacity{utl::numeric_limits<uint16_t>::digits10 + 1u};
    utl::array<char, kDigitsCapacity> digits{};
    // Cannot fail, as the buffer holds the longest a uint16_t is; nothing goes out if it did.
    utl::Result<utl::string_view> const text{utl::to_chars(digits, number)};

    if (text.IsOk()) {
      for (char const digit : text.value()) {
        Put(digit);
      }
    }
  }

  // Escaped, because a label is data: a quote in one would otherwise produce a document
  // the browser refuses whole, and that failure looks like a server fault.
  void PutString(char const* text) {
    Put('"');
    if (text != nullptr) {
      for (char const character : utl::string_view{text}) {
        if ((character == '"') || (character == '\\')) {
          Put('\\');
        }
        Put(character);
      }
    }
    Put('"');
  }

  // Whatever ends a body on this backend - an empty chunk for one, handing the stream over
  // for another.
  void Finish() {
    Flush();
    body_.get().Finish();
  }
};

}  // namespace

namespace {
/*
 * Every file a clock hands out unchanged, at the path it hands it out at.
 *
 * "/" is the panel and "/console" the console, which is the whole arrangement rather than a
 * detail: nobody types a path, they type the clock's address and take what comes, so what
 * comes is the page for the things somebody changes often, with a link to the other one in
 * its header.
 *
 * The three that follow are neither page but the home screen icon - a manifest and two PNGs -
 * which is what lets the console be installed with an icon to tap and a start without an
 * address bar.
 */
constexpr auto kAssets{utl::make_array(
    WebFrontend::AssetType{"/", kWebAppGzip, kWebAppGzipSize, "text/html", true},
    WebFrontend::AssetType{"/console", kWebPageGzip, kWebPageGzipSize, "text/html", true},
    WebFrontend::AssetType{"/manifest.webmanifest", kWebManifest, kWebManifestSize,
                           "application/manifest+json", false},
    WebFrontend::AssetType{"/icon-192.png", kWebIcon192, kWebIcon192Size, "image/png", false},
    WebFrontend::AssetType{"/icon-512.png", kWebIcon512, kWebIcon512Size, "image/png", false})};

/*
 * A backend sizes its route array with kMaxAssets, which it can see and this count it cannot.
 * Adding a file here without raising that fails the build, rather than quietly registering
 * the first five of six.
 */
static_assert(kAssets.size() <= WebFrontend::kMaxAssets,
              "WebFrontend::MaxAssets has to grow with the asset table");

// The names of an option's values, as the array "values" of its object.
void WriteValueNames(ChunkWriter& writer, message_catalog::OptionType const& option) {
  writer.Put(R"(,"values":[)");
  bool first{true};
  for (char const* const name : option.value_names) {
    if (!first) {
      writer.Put(',');
    }
    first = false;
    writer.PutString(name);
  }
  writer.Put(']');
}

// One option of a command, as the object of the catalog's JSON that the pages build forms from.
void WriteOption(ChunkWriter& writer, message_catalog::OptionType const& option) {
  writer.Put(R"({"short":")");
  writer.Put(option.short_name);
  writer.Put(R"(","label":)");
  writer.PutString(option.label);
  writer.Put(R"(,"type":)");
  writer.PutNumber(static_cast<uint16_t>(option.argument));
  writer.Put(R"(,"min":)");
  writer.PutNumber(option.minimum);
  writer.Put(R"(,"max":)");
  writer.PutNumber(option.maximum);

  /*
   * Only where it is set, so the page's form stays as it was for every option
   * that can be sent, and the read-only fields it must not offer are the ones
   * that say so.
   */
  if (option.read_only) {
    writer.Put(R"(,"readonly":true)");
  }

  if (!option.value_names.empty()) {
    WriteValueNames(writer, option);
  }
  writer.Put('}');
}

// The strip as it is lit, three bytes an LED, in the order the strip reads them.
void GatherFrame(utl::span<utl::byte> frame) {
  Pixels const& strip{Pixels::GetInstance()};
  size_t position{0u};

  for (uint_fast8_t index{0u}; index < PIXELS_NUMBER_OF_LEDS; index++) {
    Pixel const colour{strip.GetOutputPixel(static_cast<uint8_t>(index))};

    frame[position] = static_cast<utl::byte>(colour.GetGreen());
    frame[position + 1u] = static_cast<utl::byte>(colour.GetRed());
    frame[position + 2u] = static_cast<utl::byte>(colour.GetBlue());
    position += 3u;
  }
}

}  // namespace

uint8_t WebFrontend::GetNumberOfAssets() { return static_cast<uint8_t>(kAssets.size()); }

WebFrontend::AssetType const& WebFrontend::GetAsset(uint8_t index) { return kAssets[index]; }

void WebFrontend::WriteCommands(WebResponseBody& body) {
  ChunkWriter writer{body};
  writer.Put('[');

  for (uint_fast8_t index{0u}; index < message_catalog::GetNumberOfCommands(); index++) {
    message_catalog::CommandType const& command{
        message_catalog::GetCommand(static_cast<uint8_t>(index))};

    if (index > 0u) {
      writer.Put(',');
    }
    writer.Put(R"({"number":)");
    writer.PutNumber(command.number);
    writer.Put(R"(,"label":)");
    writer.PutString(command.label);
    writer.Put(R"(,"options":[)");

    bool first{true};
    for (message_catalog::OptionType const& option : command.options) {
      if (!first) {
        writer.Put(',');
      }
      first = false;
      WriteOption(writer, option);
    }
    writer.Put("]}");
  }

  writer.Put(']');
  writer.Finish();
}

void WebFrontend::WriteDisplay(WebResponseBody& body) {
  ChunkWriter writer{body};

  writer.Put(R"({"columns":)");
  writer.PutNumber(DISPLAY_CHARACTERS_NUMBER_OF_COLUMNS);
  writer.Put(R"(,"rows":)");
  writer.PutNumber(DISPLAY_CHARACTERS_NUMBER_OF_ROWS);
  writer.Put(R"(,"letters":")");

  for (uint_fast8_t index{0u}; index < DISPLAY_CHARACTERS_NUMBER_OF_CHARACTERS; index++) {
    utl::array<char, 2u> utf8{};
    uint8_t const length{ToUtf8(
        static_cast<uint8_t>(display_characters::GetCharacter(static_cast<uint8_t>(index))), utf8)};

    for (uint_fast8_t position{0u}; position < length; position++) {
      writer.Put(utf8[position]);
    }
  }

  writer.Put(R"("})");
  writer.Finish();
}

void WebFrontend::InjectCommand(utl::string_view text) {
  if (text.empty() || (text.size() > WEB_FRONTEND_MAX_FRAME_LENGTH)) {
    return;
  }

  // One more for the end of the command, which goes in with it: a command taken without its end
  // would be read together with the one after it.
  utl::array<char, WEB_FRONTEND_MAX_FRAME_LENGTH + 1u> narrowed{};
  size_t narrowed_length{ToLatin1(text, narrowed)};

  if (narrowed[narrowed_length - 1u] != Communication::GetEndOfMessageChar()) {
    narrowed[narrowed_length] = Communication::GetEndOfMessageChar();
    narrowed_length++;
  }
  WordclockSerial::GetInstance().Inject(utl::string_view{narrowed.data(), narrowed_length});
}

void WebFrontend::BroadcastLine(char const* line) {
  WebTransport& transport{WebTransport::GetInstance()};

  if (!transport.IsListening() || (line == nullptr)) {
    return;
  }

  /*
   * Widened rather than sent as it stands - see ToUtf8(). Two bytes per Latin-1 byte is
   * the worst case, so a line that is nothing but umlauts still fits and there is no
   * truncation to expect. Sized from the producer's own line length rather than from a
   * number of its own, because that is the buffer the line was assembled in.
   *
   * The bound is still checked. Nothing longer can arrive today, but this takes a plain
   * pointer and the sink it is installed as is a function pointer - the day a second
   * producer appears, an assumption written only in a comment is the one that gives.
   */
  utl::array<char, 2u * WORDCLOCK_SERIAL_LINE_LENGTH> payload{};
  size_t used{0u};

  for (char const character : utl::string_view{line}) {
    if ((used + 2u) > payload.size()) {
      break;
    }
    used += ToUtf8(static_cast<uint8_t>(character), utl::span<char>{&payload[used], 2u});
  }

  if (used == 0u) {
    return;
  }

  transport.SendText(utl::string_view{payload.data(), used});
}

void WebFrontend::BroadcastFrame() {
  WebTransport& transport{WebTransport::GetInstance()};

  if (!transport.IsListening()) {
    return;
  }

  bool const forced{force_frame_.exchange(false, std::memory_order_acq_rel)};

  if ((!forced) && (frame_countdown_ > 0u)) {
    frame_countdown_--;
    return;
  }

  frame_countdown_ = WEB_FRONTEND_FRAME_INTERVAL_TICKS - 1u;

  /* Nothing to send to, so nothing is even gathered. */
  if (!transport.HasClients()) {
    return;
  }

  utl::array<utl::byte, kFrameSize> frame{};
  GatherFrame(frame);

  if (!forced && std::equal(frame.begin(), frame.end(), last_frame_.begin())) {
    return;
  }
  last_frame_ = frame;

  transport.SendBinary(frame);
}

#endif  // WEB_FRONTEND_SUPPORT
