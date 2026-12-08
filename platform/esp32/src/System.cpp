// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the clock knows about the machine it runs on.
 */

// clang-format off
/* Ahead of System.h, which pulls in the Arduino.h that binds Serial to a macro. */
#include <WiFi.h>

#include <Preferences.h>

#include "System.h"
#include "SystemError.h"
#include "WordclockConfiguration.h"

#include "Communication/string_tools.h"
#include "utl/array.h"
#include "utl/bit.h"
#include "utl/charconv.h"
#include "utl/null_character.h"
#include "utl/span.h"
#include "utl/string_view.h"
// clang-format on

namespace {
/*
 * Its own namespace, not the one the settings blob lives in: a settings reset must not
 * take the network with it, or a clock is left that nobody can reach without a cable.
 * Both are limited to 15 characters by NVS.
 */
constexpr char const* kNetworkNamespace{"wc-network"};
constexpr char const* kSsidKey{"ssid"};
constexpr char const* kPasswordKey{"password"};
/*
 * Beside the network's own keys, in the same namespace: this is how the clock is reached as
 * well, which is what that namespace holds and what keeps it out of the settings blob the
 * core persists.
 */
constexpr char const* kConsolePasswordKey{"console-pass"};
// Fixed, and printed in the 401's realm so nobody has to guess it. Not a secret: what is
// secret is the password beside it.
constexpr char kConsoleUserName[] = "wordclock";

constexpr uint32_t kBytesPerKibibyte{1024u};

bool IsNetworkJoined() { return WiFi.status() == WL_CONNECTED; }

/*
 * Base64, written here rather than taken from the core's own. Two reasons, and the second is
 * the better one: the core offers only an encoder anyway, and its encoder answers an Arduino
 * String - a heap allocation on a path that runs once per HTTP request, for twenty bytes that
 * fit on the stack. Encoding is also all this needs, since what it compares against is what a
 * browser would have sent.
 *
 * Padding included, because a browser's header carries it and a comparison of the two has to
 * see the same string.
 */
void ToBase64(char const* plain, size_t length, char* target, size_t capacity) {
  static constexpr char kAlphabet[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  // Three bytes of the input are four characters of six bits each, the first in the top bits.
  using TripleBits = utl::Bit<uint32_t>;  // Three bytes, read as four sextets.
  static constexpr uint8_t kByteBits{8u};
  static constexpr uint8_t kSextetBits{6u};
  static constexpr uint32_t kSextetMask{0x3Fu};
  size_t out{0u};

  for (size_t in{0u}; in < length; in += 3u) {
    uint32_t const byte0{static_cast<uint8_t>(plain[in])};
    uint32_t const byte1{((in + 1u) < length) ? static_cast<uint8_t>(plain[in + 1u]) : 0u};
    uint32_t const byte2{((in + 2u) < length) ? static_cast<uint8_t>(plain[in + 2u]) : 0u};
    uint32_t const triple{TripleBits::Combine(TripleBits::ShiftUp(byte0, 2u * kByteBits),
                                              TripleBits::ShiftUp(byte1, kByteBits), byte2)};

    if ((out + 4u) >= capacity) {
      break;
    }

    target[out++] = kAlphabet[TripleBits::ReadBitGroup(triple, kSextetMask, 3u * kSextetBits)];
    target[out++] = kAlphabet[TripleBits::ReadBitGroup(triple, kSextetMask, 2u * kSextetBits)];
    target[out++] = ((in + 1u) < length)
                        ? kAlphabet[TripleBits::ReadBitGroup(triple, kSextetMask, kSextetBits)]
                        : '=';
    target[out++] =
        ((in + 2u) < length) ? kAlphabet[TripleBits::ReadBitGroup(triple, kSextetMask)] : '=';
  }
  target[out] = utl::kNullCharacter;
}

/*
 * Reads one stored string into a buffer that has room for it, terminator included. A missing
 * key, or one too long for the buffer, answers SystemError::kNotFound: the framework's
 * getString() counts the terminator, so an empty value answers 1 and reads as stored - an open
 * network's empty pass phrase does. ReadStoredSsid() takes an empty name for none.
 */
utl::Status ReadStoredString(char const* key, char* string, size_t capacity) {
  string[0u] = utl::kNullCharacter;

  Preferences store;
  if (!store.begin(kNetworkNamespace, true)) {
    return SystemError::kNotStored;
  }

  size_t const length{store.getString(key, string, capacity)};
  store.end();

  if (length == 0u) {
    return SystemError::kNotFound;
  }

  return utl::Status::Ok();
}

// What was compiled in, which is what a clock that was flashed with a WordclockSecrets.h
// still comes up with. Stored credentials win over it: they are the later word.
/*
 * Reads the stored name, and answers whether there is one that names a network. Empty counts as
 * none: the framework's getString() answers an empty value with 1, as it counts the terminator,
 * and a name stored empty by a firmware before SetNetworkCredentials() removed it would otherwise
 * be joined.
 */
bool ReadStoredSsid(char* ssid) {
  return ReadStoredString(kSsidKey, ssid, System::kSsidStringLength).IsOk() &&
         (ssid[0u] != utl::kNullCharacter);
}

constexpr bool IsSsidCompiledIn() { return sizeof(WORDCLOCK_WIFI_SSID) > 1u; }

// Copies into the caller's buffer only if the whole string fits, so a value that grew
// past what the field was sized for is reported as no value rather than as half of one.
utl::Status CopyIfItFits(char const* value, char* string, size_t capacity) {
  string[0u] = utl::kNullCharacter;

  if (utl::string_view{value}.size() >= capacity) {
    return SystemError::kInvalidString;
  }

  string_tools::StringCopy(utl::span<char>{string, capacity}, value);
  return utl::Status::Ok();
}

}  // namespace

/*
 * Instance methods, though some of them read no member: they are the interface the
 * firmware core calls through GetInstance(), and every backend - the simulator's
 * stand-ins included - offers it that way. Whether this backend's implementation
 * happens to need a member is its own detail, and answering the check would carry
 * that detail into the interface.
 * The ones it would make const drive the hardware, which a const would deny.
 */
// NOLINTBEGIN(readability-convert-member-functions-to-static)
// NOLINTBEGIN(readability-make-member-function-const)
utl::Result<uint16_t> System::GetFreeMemoryInKibibytes() const {
  return static_cast<uint16_t>(ESP.getFreeHeap() / kBytesPerKibibyte);
}

utl::Status System::GetNetworkAddress(char* string) const {
  string[0u] = utl::kNullCharacter;

  if (!IsNetworkJoined()) {
    return SystemError::kNotJoined;
  }

  return CopyIfItFits(WiFi.localIP().toString().c_str(), string, kAddressStringLength);
}

utl::Status System::GetLinkQuality(char* string) const {
  string[0u] = utl::kNullCharacter;

  if (!IsNetworkJoined()) {
    return SystemError::kNotJoined;
  }

  /*
   * The end leaves the terminator's char. A strength that does not fit is refused, and the
   * string emptied again: to_chars() has written the digits that fitted by the time it finds
   * out that the rest does not.
   */
  utl::Result<char*> const number_end{
      utl::to_chars(string, &string[kLinkQualityStringLength - 1u], static_cast<int>(WiFi.RSSI()))};
  if (!number_end.IsOk()) {
    string[0u] = utl::kNullCharacter;
    return number_end.status();
  }
  *number_end.value() = utl::kNullCharacter;
  return utl::Status::Ok();
}

utl::Status System::GetNetworkSsid(char* ssid) const {
  if (ReadStoredSsid(ssid)) {
    return utl::Status::Ok();
  }

  if (IsSsidCompiledIn()) {
    return CopyIfItFits(WORDCLOCK_WIFI_SSID, ssid, kSsidStringLength);
  }

  ssid[0u] = utl::kNullCharacter;
  return SystemError::kNotConfigured;
}

bool System::IsNetworkConfigured() const {
  utl::array<char, kSsidStringLength> ssid{};

  return GetNetworkSsid(ssid.data()).IsOk();
}

utl::Status System::SetNetworkCredentials(char const* ssid, char const* password) {
  if ((ssid == nullptr) || (password == nullptr)) {
    return SystemError::kInvalidString;
  }
  if (utl::string_view{ssid}.size() >= kSsidStringLength) {
    return SystemError::kInvalidString;
  }
  if (utl::string_view{password}.size() >= kPasswordStringLength) {
    return SystemError::kInvalidString;
  }

  Preferences store;
  if (!store.begin(kNetworkNamespace, false)) {
    return SystemError::kNotStored;
  }

  /*
   * An empty name forgets the network: both keys go, as an empty value written would read
   * back as stored, and 13 -S -P joined a network with no name instead of opening the access
   * point. An empty pass phrase is kept, as it is an open network's.
   */
  bool stored{false};
  if (ssid[0u] == utl::kNullCharacter) {
    store.remove(kSsidKey);
    store.remove(kPasswordKey);
    stored = !store.isKey(kSsidKey);
  } else {
    stored = (store.putString(kSsidKey, ssid) == utl::string_view{ssid}.size()) &&
             (store.putString(kPasswordKey, password) == utl::string_view{password}.size());
  }
  store.end();

  if (!stored) {
    return SystemError::kNotStored;
  }

  StartNetwork();
  return utl::Status::Ok();
}

/*
 * Without the access point, "configurable at runtime" would still mean a cable for the first
 * time. A pass phrase shared by every clock of this firmware would protect nothing, and one
 * printed on the case is a support case of its own.
 */
void System::StartNetwork() {
  utl::array<char, kSsidStringLength> ssid{};
  utl::array<char, kPasswordStringLength> password{};

  // The pass phrase from where the name came from: a stored one, which may be empty for an
  // open network, beside a stored name; the compiled-in one beside the compiled-in name.
  if (ReadStoredSsid(ssid.data())) {
    (void)ReadStoredString(kPasswordKey, password.data(), kPasswordStringLength);
  } else if (GetNetworkSsid(ssid.data()).IsOk()) {
    (void)CopyIfItFits(WORDCLOCK_WIFI_PASSWORD, password.data(), kPasswordStringLength);
  } else {
    // Arduino's WiFi object, as the core writes it; the host suite's stand-in is an object too.
    WiFi.mode(WIFI_AP);  // NOLINT(readability-static-accessed-through-instance)
    WiFi.softAP(SYSTEM_ACCESS_POINT_SSID);
    return;
  }

  WiFi.mode(WIFI_STA);  // NOLINT(readability-static-accessed-through-instance)
  // Reconnecting is left to the core, so a router that reboots does not take the clock's
  // time source with it for good.
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(WORDCLOCK_WIFI_MODEM_SLEEP);
  WiFi.begin(ssid.data(), password.data());
}

void System::PerformPendingRestart() {
  if (!restart_pending_) {
    return;
  }

  Serial.flush();
  ESP.restart();
}

/*
 * The same call the application makes at start-up rather than a reach into SNTP: installing
 * the servers again is what restarts the query, and it keeps the zone rule in one place - a
 * second installation of the servers alone would leave the rule to be repeated here.
 */
utl::Status System::ResynchroniseTime() {
  if (!IsNetworkJoined()) {
    return SystemError::kNotJoined;
  }

  configTzTime(WORDCLOCK_TIMEZONE, WORDCLOCK_NTP_SERVER_PRIMARY, WORDCLOCK_NTP_SERVER_SECONDARY);
  return utl::Status::Ok();
}

/*
 * Meant to be refused where no network was ever configured, which is a clock running on the
 * serial line alone - there is nothing to reconnect to, and answering Ok would say there
 * was. What it asks is narrower than that: see the warning in System.h.
 */
utl::Status System::ReconnectNetwork() {
  // A stored network as well as a compiled-in one: asked for the compiled-in SSID alone, as
  // this was, it refused a network entered with command 13.
  if (!IsNetworkConfigured()) {
    return SystemError::kNotConfigured;
  }

  if (!WiFi.reconnect()) {
    return SystemError::kRefused;
  }

  return utl::Status::Ok();
}

bool System::IsConsoleProtected() const {
  utl::array<char, kPasswordStringLength> password{};

  return ReadStoredString(kConsolePasswordKey, password.data(), kPasswordStringLength).IsOk();
}

/*
 * Encoded once and compared as a string, because the core here can encode base64 and not
 * decode it - so the cheaper direction is to build the value a browser would send and compare
 * that, rather than to unpack what it did send.
 */
bool System::IsConsoleCredentialValid(char const* credential) const {
  if (credential == nullptr) {
    return false;
  }

  utl::array<char, kPasswordStringLength> password{};
  if (!ReadStoredString(kConsolePasswordKey, password.data(), kPasswordStringLength).IsOk()) {
    return true;
  }

  // The user name, a colon and the password, and its terminator; and that in base64, and its own.
  constexpr size_t kExpectedLength{kPasswordStringLength + sizeof(kConsoleUserName) + 1u};
  constexpr size_t kEncodedLength{((kExpectedLength + 2u) / 3u * 4u) + 1u};
  utl::array<char, kExpectedLength> expected{};
  // Sized for the longest password, so it cannot be cut; a cut one is refused all the same.
  if (!(string_tools::StringAppend(expected, kConsoleUserName) &&
        string_tools::StringAppend(expected, ":") &&
        string_tools::StringAppend(expected, password.data()))) {
    return false;
  }

  utl::array<char, kEncodedLength> encoded{};
  ToBase64(expected.data(), utl::string_view{expected.data()}.size(), encoded.data(),
           encoded.size());

  // The whole of both, length included: a comparison on the shorter of the two would accept a
  // prefix, which for a password is the one comparison that must not be lenient.
  return utl::string_view{credential} == utl::string_view{encoded.data()};
}

utl::Status System::SetConsolePassword(char const* password) {
  if (password == nullptr) {
    return SystemError::kInvalidString;
  }
  if (utl::string_view{password}.size() >= kPasswordStringLength) {
    return SystemError::kInvalidString;
  }

  Preferences store;
  if (!store.begin(kNetworkNamespace, false)) {
    return SystemError::kNotStored;
  }

  /*
   * An empty password removes the key rather than storing nothing under it, so that
   * IsConsoleProtected() has one state to recognise instead of two. A key that was never there
   * is the state being asked for, as on the RP2350, so its absence is not a failure to report:
   * remove() answers false for it.
   */
  bool const stored{
      (password[0u] == utl::kNullCharacter)
          ? (!store.isKey(kConsolePasswordKey) || store.remove(kConsolePasswordKey))
          : (store.putString(kConsolePasswordKey, password) == utl::string_view{password}.size())};
  store.end();

  if (!stored) {
    return SystemError::kNotStored;
  }
  return utl::Status::Ok();
}
// NOLINTEND(readability-make-member-function-const)
// NOLINTEND(readability-convert-member-functions-to-static)
