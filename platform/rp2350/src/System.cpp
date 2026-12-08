// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the clock knows about the machine it runs on.
 */

// clang-format off
/* Ahead of System.h, which pulls in the Arduino.h that binds Serial to a macro. */
#include <WiFi.h>

#include <LittleFS.h>
#include <WiFiNTP.h>

#include "System.h"
#include "SystemError.h"
#include "TimeSync.h"
#include "WordclockConfiguration.h"

#include "Communication/string_tools.h"
#include "utl/array.h"
#include "utl/charconv.h"
#include "utl/null_character.h"
#include "utl/string_view.h"
// clang-format on

namespace {
/*
 * Its own directory, not the one the settings blob lives in: a settings reset must not
 * take the network with it, or a clock is left that nobody can reach without a cable.
 */
constexpr char kNetworkNamespace[] = "wc-network";
constexpr char kSsidKey[] = "ssid";
constexpr char kPasswordKey[] = "password";
/*
 * Beside the network's own keys and in the same directory: this is how the clock is reached
 * as well, which is what that namespace holds and what keeps it out of the settings blob the
 * core persists.
 */
constexpr char kConsolePasswordKey[] = "console-pass";
// Appended to a file's path while it is being written, see WriteStoredString().
constexpr char kStagedSuffix[] = ".new";

// The separator, the namespace, the separator, the key and the terminator.
constexpr size_t CredentialPathLength(size_t key_size) {
  return 1u + (sizeof(kNetworkNamespace) - 1u) + 1u + (key_size - 1u) + 1u;
}

constexpr size_t kCredentialPathLength{32u};
static_assert((CredentialPathLength(sizeof(kSsidKey)) <= kCredentialPathLength) &&
                  (CredentialPathLength(sizeof(kPasswordKey)) <= kCredentialPathLength) &&
                  (CredentialPathLength(sizeof(kConsolePasswordKey)) <= kCredentialPathLength),
              "System: a credential's path does not fit kCredentialPathLength");
// A path with the staged suffix behind it.
constexpr size_t kStagedPathLength{kCredentialPathLength + sizeof(kStagedSuffix) - 1u};

constexpr uint32_t kBytesPerKibibyte{1024u};

/*
 * One file per key under a directory named after the namespace, which is what this core
 * offers in place of the IDF's key-value store. The two names the ESP32 backend uses are
 * kept so that both read the same way, and Storage does the same with its own pair.
 *
 * Mounted on the first call and only then: a filesystem that did not mount stays unmounted
 * until the next start.
 */
bool IsCredentialStoreReady() {
  static bool was_tried{false};
  static bool is_mounted{false};

  if (!was_tried) {
    was_tried = true;
    is_mounted = LittleFS.begin();
  }

  return is_mounted;
}

void BuildCredentialPath(char const* key, char* path, size_t capacity) {
  // The namespace and the keys are this file's own constants, and the assertion beside
  // kCredentialPathLength holds the longest pair to it, so the appends are whole.
  path[0u] = utl::kNullCharacter;
  (void)(string_tools::StringAppend(path, "/", capacity) &&
         string_tools::StringAppend(path, kNetworkNamespace, capacity) &&
         string_tools::StringAppend(path, "/", capacity) &&
         string_tools::StringAppend(path, key, capacity));
}

// Reads one stored string into a buffer that has room for it, terminator included. An
// empty answer and a missing key are the same thing here: a network nobody entered.
utl::Status ReadStoredString(char const* key, char* string, size_t capacity) {
  // No room even for the terminator, and capacity - 1 below would wrap.
  if (capacity == 0u) {
    return SystemError::kInvalidString;
  }

  string[0u] = utl::kNullCharacter;

  if (!IsCredentialStoreReady()) {
    return SystemError::kNotStored;
  }

  utl::array<char, kCredentialPathLength> path{};
  BuildCredentialPath(key, path.data(), path.size());

  File stored{LittleFS.open(path.data(), "r")};
  if (!stored) {
    return SystemError::kNotFound;
  }

  // One short of the capacity, so the terminator this writes is always inside the
  // buffer however long the file turned out to be.
  size_t const length{
      static_cast<size_t>(stored.read(reinterpret_cast<uint8_t*>(string), capacity - 1u))};
  stored.close();

  string[length] = utl::kNullCharacter;

  if (length == 0u) {
    return SystemError::kNotFound;
  }

  return utl::Status::Ok();
}

/*
 * Replaces one stored string, whole or not at all. It is written beside the file and renamed over
 * it only once every byte is written, which LittleFS does in one step: a write that stops part way
 * used to leave the part as the value, a password nobody had chosen.
 */
utl::Status WriteStoredString(char const* key, char const* string) {
  if (!IsCredentialStoreReady()) {
    return SystemError::kNotStored;
  }

  utl::array<char, kCredentialPathLength> path{};
  utl::array<char, kStagedPathLength> staged{};
  LittleFS.mkdir(kNetworkNamespace);
  BuildCredentialPath(key, path.data(), path.size());
  // kStagedPathLength holds a path and the suffix.
  string_tools::StringCopy(staged.data(), path.data(), staged.size());
  (void)string_tools::StringAppend(staged.data(), kStagedSuffix, staged.size());

  File stored{LittleFS.open(staged.data(), "w")};
  if (!stored) {
    return SystemError::kNotStored;
  }

  size_t const length{utl::string_view{string}.size()};
  size_t const written{stored.write(reinterpret_cast<uint8_t const*>(string), length)};
  stored.close();

  if ((written != length) || !LittleFS.rename(staged.data(), path.data())) {
    LittleFS.remove(staged.data());
    return SystemError::kNotStored;
  }
  return utl::Status::Ok();
}

// What was compiled in, which is what a clock that was flashed with a WordclockSecrets.h
// still comes up with. Stored credentials win over it: they are the later word.
constexpr bool IsSsidCompiledIn() { return sizeof(WORDCLOCK_WIFI_SSID) > 1u; }

// Copies into the caller's buffer only if the whole string fits, so a value that grew
// past what the field was sized for is reported as no value rather than as half of one.
utl::Status CopyIfItFits(char const* value, char* string, size_t capacity) {
  string[0u] = utl::kNullCharacter;

  if (utl::string_view{value}.size() >= capacity) {
    return SystemError::kInvalidString;
  }

  string_tools::StringCopy(string, value, capacity);
  return utl::Status::Ok();
}

/*
 * Power saving is a mode on this core rather than a flag: the default one is the modem sleep
 * the ESP32 backend asks for by name, and the aggressive one adds latency a console typed into
 * would notice.
 */
void SetPowerSaving() {
  if (WORDCLOCK_WIFI_MODEM_SLEEP) {
    WiFi.defaultLowPowerMode();
  } else {
    WiFi.noLowPowerMode();
  }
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
  return static_cast<uint16_t>(rp2040.getFreeHeap() / kBytesPerKibibyte);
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

bool System::IsNetworkJoined() const {
  return !access_point_open_ && (WiFi.status() == WL_CONNECTED);
}

utl::Status System::GetNetworkSsid(char* ssid) const {
  if (ReadStoredString(kSsidKey, ssid, kSsidStringLength).IsOk()) {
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

/*
 * Both halves are written before anything is joined, so that a pair that failed half way is
 * not joined now. The next start reads whatever the store holds then, which can be one of
 * each; the block in System.h warns of it.
 */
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

  utl::Status const status{WriteStoredString(kSsidKey, ssid).AndThen([password] {
    return WriteStoredString(kPasswordKey, password);
  })};
  if (status.IsOk()) {
    StartNetwork();
  }
  return status;
}

/*
 * Without the access point, "configurable at runtime" would still mean a cable for the
 * first time. It is open, and closes as soon as a network is entered: a pass phrase shared
 * by every clock of this firmware would protect nothing, and one printed on the case is a
 * support case of its own.
 */
void System::StartNetwork() {
  utl::array<char, kSsidStringLength> ssid{};
  utl::array<char, kPasswordStringLength> password{};

  /*
   * The pass phrase from where the name came from: beside a stored name the stored one, which
   * ReadStoredString() leaves empty for an open network's empty file; beside the compiled-in
   * name the compiled-in one. Taken for none stored, an open network's empty pass phrase used
   * to be replaced by the compiled-in one.
   */
  if (ReadStoredString(kSsidKey, ssid.data(), kSsidStringLength).IsOk()) {
    (void)ReadStoredString(kPasswordKey, password.data(), kPasswordStringLength);
  } else if (GetNetworkSsid(ssid.data()).IsOk()) {
    (void)CopyIfItFits(WORDCLOCK_WIFI_PASSWORD, password.data(), kPasswordStringLength);
  } else {
    access_point_open_ = true;
    WiFi.mode(WIFI_AP);
    WiFi.softAP(SYSTEM_ACCESS_POINT_SSID);
    return;
  }

  access_point_open_ = false;
  WiFi.mode(WIFI_STA);
  SetPowerSaving();

  /*
   * No setAutoReconnect() here: this core has none, and joining again is what stands in
   * for it - see ReconnectNetwork(), which the command calls and which this function is
   * the whole of. A router that reboots therefore needs that command, where the ESP32
   * recovers on its own.
   */
  WiFi.begin(ssid.data(), password.data());
}

void System::PerformPendingRestart() {
  if (!restart_pending_) {
    return;
  }

  Serial.flush();
  rp2040.restart();
}

// The same call the application makes once the link is up, rather than a reach into NTP:
// starting the servers again is what restarts the query.
utl::Status System::ResynchroniseTime() {
  if (!IsNetworkJoined()) {
    return SystemError::kNotJoined;
  }

  /* The rule is already in place from start-up; only the servers are asked again. */
  wordclock_time::StartTimeServers();
  return utl::Status::Ok();
}

/*
 * Refused where no network was ever configured, which is a clock running on its access point
 * or the serial line alone - there is nothing to reconnect to, and Ok would say there was.
 */
utl::Status System::ReconnectNetwork() {
  // Nothing configured is nothing to reconnect to. IsNetworkConfigured() rather than the
  // compiled-in name alone, because credentials entered over the console count too.
  if (!IsNetworkConfigured()) {
    return SystemError::kNotConfigured;
  }

  /*
   * Joining again rather than a reconnect() this core does not have. StartNetwork()
   * re-reads the stored credentials on its way, so this also picks up a network that was
   * entered while the old one was still being retried.
   */
  StartNetwork();

  return utl::Status::Ok();
}

bool System::IsConsoleProtected() const {
  utl::array<char, kPasswordStringLength> password{};

  return ReadStoredString(kConsolePasswordKey, password.data(), kPasswordStringLength).IsOk();
}

utl::Status System::GetConsolePassword(char* password, size_t capacity) const {
  if (password == nullptr) {
    return SystemError::kInvalidString;
  }

  return ReadStoredString(kConsolePasswordKey, password, capacity);
}

utl::Status System::SetConsolePassword(char const* password) {
  if (password == nullptr) {
    return SystemError::kInvalidString;
  }
  if (utl::string_view{password}.size() >= kPasswordStringLength) {
    return SystemError::kInvalidString;
  }

  /*
   * An empty password removes the file rather than writing an empty one, so that
   * IsConsoleProtected() has one state to recognise instead of two - and ReadStoredString()
   * answers SystemError::kNotFound for an empty file as well as for a missing one, which would
   * otherwise make the two indistinguishable by accident rather than on purpose.
   */
  if (password[0u] == utl::kNullCharacter) {
    if (!IsCredentialStoreReady()) {
      return SystemError::kNotStored;
    }

    utl::array<char, kCredentialPathLength> path{};
    BuildCredentialPath(kConsolePasswordKey, path.data(), path.size());
    // A file that was never there is the state being asked for, so its absence is not a
    // failure to report.
    LittleFS.remove(path.data());
    return utl::Status::Ok();
  }

  return WriteStoredString(kConsolePasswordKey, password);
}
// NOLINTEND(readability-make-member-function-const)
// NOLINTEND(readability-convert-member-functions-to-static)
