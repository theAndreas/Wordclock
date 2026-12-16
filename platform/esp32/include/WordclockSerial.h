// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The port Serial is bound to: the UART plus an injected line source.
 *
 * Communication reads its commands one character at a time out of Serial, and every answer goes
 * back out through the same object. A second front end - a web socket - therefore does not need a
 * protocol of its own: it needs to reach this port. That is the same trick the simulator plays,
 * where Serial is bound to a shim that writes into two text controls.
 *
 * Reading takes the UART first and the injected characters second, so a console on the wire is
 * never starved by a busy network client.
 *
 * Writing goes to the UART as it happens and is collected into a line at the same time. A whole
 * line is what a web socket wants - one frame per answer rather than one per character - so the
 * line sink is called when a line ends, from println(), or when it fills the buffer, not for every
 * character.
 *
 * This header deliberately includes no Arduino header. Arduino.h next to it includes the core's and
 * then binds Serial to this class, so including one from here would close that circle.
 */

#ifndef WORDCLOCK_PLATFORM_ESP32_INCLUDE_WORDCLOCKSERIAL_H_
#define WORDCLOCK_PLATFORM_ESP32_INCLUDE_WORDCLOCKSERIAL_H_

#include <stddef.h>
#include <stdint.h>

#include <array>
#include <atomic>
#include <mutex>

#include "utl/bit.h"

/*
 * Only ever used as a pointer, so the declaration is enough - and it has to be made here
 * rather than taken from a header, see the note about the include circle above. The core
 * declares it the same way.
 */
/*!
 * \brief The type of a string in flash, as Arduino's; only declared, as F() makes a pointer to it.
 */
class __FlashStringHelper;

/*
 * Declared rather than included, for the same circle: Utl's error headers include Arduino.h,
 * which includes this one, so utl/status.h from here would reach its own error group half
 * read, and utl/string_view.h includes one. Inject() only declares them; its callers include
 * utl/status.h and utl/string_view.h themselves.
 *
 * The names are Utl's, spelled as Utl spells them and documented there.
 */
/*! \cond */
namespace utl {
class Status;
template <typename CharT>
class basic_string_view;                      // NOLINT(readability-identifier-naming)
using string_view = basic_string_view<char>;  // NOLINT(readability-identifier-naming)
}  // namespace utl
/*! \endcond */

// The configuration: what a build chooses, which docs/conventions.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
/*!
 * \brief The room for one answer line.
 *
 * A line holds at most WORDCLOCK_SERIAL_LINE_LENGTH - 1 characters and its terminator. Longer
 * output is flushed early rather than truncated, which costs a web socket client a split line and
 * keeps the UART's output complete. WebFrontend sizes the buffer it widens a line into by it.
 */
#define WORDCLOCK_SERIAL_LINE_LENGTH 160u

/*!
 * \brief The room for injected characters not read yet; a power of two, and it holds one less.
 *
 * Room for a command in flight. A command is short, and Communication drains this every
 * COMMUNICATION_TASK_CYCLE ticks, up to the end of one command per call, so this only has to
 * bridge what arrives between two of those calls. Must be a power of two, which is what lets the
 * indices wrap by masking.
 */
#define WORDCLOCK_SERIAL_INJECT_BUFFER_SIZE 256u
// NOLINTEND(cppcoreguidelines-macro-usage)

/*!
 * \brief The port the web front end reaches by this name.
 *
 * WebFrontend hands a browser's command to it with Inject(), as though it had been typed. The
 * backend's server installs the sink every finished answer line goes to with SetLineSink().
 *
 * On the ESP32 it is a class of its own, which `Serial` is bound to by this platform's Arduino.h,
 * with a lock-free buffer the web server's task injects into. It stands in for the core's own
 * `Serial`, wordclock_platform::HardwarePort(): it reads that port first and the injected
 * characters second, and writes to that port as it goes while it collects each line for the sink.
 *
 * The writers keep one line buffer and hold a lock while they print, as WebInterface prints from
 * the web server's task as well as the firmware's, when an update is refused and when a web socket
 * client finds no room. A line from the one is not run into a line from the other.
 */
class WordclockSerial {
 public:
  /*!
   * \brief A function a finished output line is handed to, terminated and without its line end.
   *
   * A plain function pointer rather than std::function: this is called on every finished line,
   * and nothing here allocates.
   */
  using LineSinkType = void (*)(char const*);

 private:
  static constexpr size_t kLineLength{WORDCLOCK_SERIAL_LINE_LENGTH};
  static constexpr size_t kInjectBufferSize{WORDCLOCK_SERIAL_INJECT_BUFFER_SIZE};

  static_assert(utl::Bit<size_t>::ReadBitGroup(kInjectBufferSize, kInjectBufferSize - 1u) == 0u,
                "WordclockSerial: the inject buffer size has to be a power of two");

  // std::array, not utl::array: Utl's array includes its errors, and so this header, the circle
  // above.
  std::array<char, kLineLength> line_buffer_{};
  size_t line_used_{0u};
  /*
   * Held through every print and println, so that a line printed from the web server's task
   * does not run into one printed from the firmware's: both share line_buffer_ and line_used_,
   * and without it a line could run one byte past the buffer. Recursive, as print(const char*)
   * prints each character through print(char).
   */
  std::recursive_mutex output_mutex_;

  std::array<char, kInjectBufferSize> inject_buffer_{};
  /*
   * One producer - the web server's task - and one consumer, the firmware's tick. That
   * is what makes two atomic indices enough and a lock unnecessary: each side writes
   * only its own index and reads only the other's. esp_http_server serves its handlers
   * from a single task, so the one-producer premise holds; a second injecting task
   * would break it and would need a mutex here.
   *
   * Not a utl::spsc_queue, which is for one core: its counts are volatile bytes and its fences
   * the compiler's, which order nothing between two cores. The server's task runs on core 0,
   * pinned by WebInterface's MakeServerConfig(), and loop()'s on the core Arduino runs it on, 1 on
   * the S3, so it takes std::atomic, whose acquire and release order the processor too.
   */
  std::atomic<size_t> inject_head_{0u};
  std::atomic<size_t> inject_tail_{0u};

  LineSinkType line_sink_{nullptr};

  static constexpr size_t NextIndex(size_t index) {
    return utl::Bit<size_t>::ReadBitGroup(index + 1u, kInjectBufferSize - 1u);
  }

  /*
   * The reader's question, so the head is the index to acquire: the producer releases it after
   * the characters it points past, and only its acquire makes them visible here. The tail is
   * the reader's own.
   */
  [[nodiscard]] bool IsInjectEmpty() const {
    return inject_tail_.load(std::memory_order_relaxed) ==
           inject_head_.load(std::memory_order_acquire);
  }
  char ReadInjected();
  void AppendToLine(char character);
  void FlushLine();

  WordclockSerial() {}
  ~WordclockSerial() = default;

 public:
  /*! \brief Returns the one port, which Serial names. */
  static WordclockSerial& GetInstance() {
    static WordclockSerial singleton_instance;
    return singleton_instance;
  }

  /*! \brief Not copied: GetInstance() hands out the one there is. */
  WordclockSerial(WordclockSerial const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  WordclockSerial& operator=(WordclockSerial const&) = delete;

  // Here and below, a NOLINT keeps the name Arduino's Serial gives it: the firmware core is
  // written against that API, and this class stands in for it.
  /*!
   * \brief Opens the core's own port at `baud_rate`, as Arduino's begin().
   *
   * \param[in] baud_rate The baud rate.
   */
  // NOLINTNEXTLINE(google-runtime-int): the type of Arduino's begin(), which it stands in for
  void begin(unsigned long baud_rate);  // NOLINT(readability-identifier-naming,runtime/int)

  /*!
   * \brief Returns the most characters the input holds, injected and not read yet.
   *
   * What Inject() takes at most when nothing waits.
   */
  // One less than the buffer: the slot the ring keeps empty tells a full buffer from an empty one.
  static constexpr size_t GetInjectCapacity() { return kInjectBufferSize - 1u; }

  /*!
   * \brief Installs the function every finished output line goes to.
   *
   * Whoever wants the answers registers here. Nothing is registered by default, so the firmware
   * runs with the UART alone until a front end asks for them; WebInterface::Begin() installs its
   * own once its server runs. The sink is called from the task that printed the line.
   *
   * \param[in] line_sink The function, or nullptr for none.
   */
  void SetLineSink(LineSinkType line_sink) { line_sink_ = line_sink; }

  /*!
   * \brief Hands `text` to the port's input, as though it had been typed.
   *
   * For the web server's task, the one producer the buffer is built for; see the note on the
   * indices. The characters go in all together or not at all. A buffer without room for all of
   * them takes none rather than overwriting what has not been read yet, and rather than keeping a
   * part: either would splice two commands into one that parses as neither.
   *
   * \param[in] text The characters; they need not be terminated.
   * \return Ok, or CommunicationError::kNoCharacters for an empty `text`, or
   *         CommunicationError::kBufferFull if the buffer has no room for all of them, which takes
   *         none.
   */
  utl::Status Inject(utl::string_view text);

  // The interface Communication uses
  /*!
   * \brief Returns the characters waiting on the core's port, or 1 while only injected ones wait.
   */
  [[nodiscard]] int available() const;  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Takes the next character, from the core's port before the injected ones.
   *
   * The UART is served first so that a console on the wire keeps working while a network client
   * is busy - the wire is where one debugs a clock whose network is the problem.
   *
   * \return The character, as an unsigned char, or -1 when there is none.
   */
  int read();  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Ends the line: writes a carriage return and a line feed, and hands the line to the sink.
   *
   * An empty line is not handed over, because println() is also used to terminate output that
   * print() already ended with a newline - passing that on would send a blank frame after every
   * answer.
   */
  void println();  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Writes `text`, character by character, as print(char) does.
   *
   * \param[in] text The text, terminated, or nullptr, which writes nothing.
   */
  void print(char const* text);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Writes `number` in decimal, with a minus sign if it is negative.
   *
   * \param[in] number The number.
   */
  void print(int number);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Writes `text` and ends the line, as print() and println() do.
   *
   * \param[in] text The text, terminated, or nullptr, which ends the line alone.
   */
  void println(char const* text);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Writes `number` in decimal and ends the line, as print() and println() do.
   *
   * \param[in] number The number.
   */
  void println(int number);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Writes one character, to the core's port and into the line being collected.
   *
   * A newline is treated as the end of the line rather than as content, the same way the
   * simulator's shim does it - the firmware ends some of its output with print('\\n') instead of
   * println(), and a line sink that did not notice would run two answers together.
   *
   * \param[in] character The character.
   */
  void print(char character);  // NOLINT(readability-identifier-naming)

  /*!
   * \copydoc print(const char*)
   *
   * The overload for what F() makes on the target. Flash is read through the same address space
   * here, so what F() wrapped is read as an ordinary string, as the simulator's SerialShim reads
   * what its F() wrapped.
   */
  void print(__FlashStringHelper const* text);  // NOLINT(readability-identifier-naming)

  /*!
   * \copydoc println(const char*)
   *
   * The overload for what F() makes on the target, which is read as an ordinary string.
   */
  void println(__FlashStringHelper const* text);  // NOLINT(readability-identifier-naming)

  /*!
   * \brief Waits until the core's port has sent what it was given.
   *
   * Only one caller so far, and it is the one that matters: the restart, which would otherwise
   * cut its own answer in half. Says nothing about the web socket, whose frames leave from the
   * server's task.
   */
  void flush();  // NOLINT(readability-identifier-naming)
};

#endif  // WORDCLOCK_PLATFORM_ESP32_INCLUDE_WORDCLOCKSERIAL_H_
