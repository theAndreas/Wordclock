// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * Checks the one thing the whole web console rests on: that an injected character takes
 * exactly the same path through Communication as one typed on the wire, and that answers
 * come out one line at a time.
 */
#include <gtest/gtest.h>

#include <cstdio>
#include <string>
#include <vector>

#include "Arduino.h"
#include "Communication.h"
#include "CommunicationError.h"
#include "MsgCmdParser.h"
#include "MsgCmdRemoteProcedureCallParser.h"
#include "Overlays.h"
#include "Uptime.h"
#include "Version.h"
#include "utl/status.h"
#include "utl/string_view.h"
#include "utl/utility.h"

namespace {

std::vector<std::string> lines;
void CollectLine(char const* line) { lines.emplace_back(line); }

// The port, with what it emits collected in `lines`: every case reads its answers there. Its
// input starts empty, whatever a case before left in it.
WordclockSerial& Port() {
  WordclockSerial& port{WordclockSerial::GetInstance()};
  port.SetLineSink(CollectLine);
  while (port.available() > 0) {
    static_cast<void>(port.read());
  }
  return port;
}

/*
 * The answer to one message, injected as the web console injects it. Ticked until the answer
 * appears rather than exactly twice: the task reads on one call and parses on the next, and a
 * message left over from an earlier check would otherwise shift every answer by one.
 */
std::string AnswerTo(char const* message) {
  WordclockSerial& port{Port()};
  Communication& communication{Communication::GetInstance()};

  lines.clear();
  port.Inject(message);
  for (int tick{0}; (tick < 8) && lines.empty(); tick++) {
    communication.Task();
  }
  return lines.empty() ? std::string() : lines[0];
}

// Drains the port's input, in the order it reads it.
std::string ReadAll(WordclockSerial& port) {
  std::string read;
  while (port.available() > 0) {
    read.push_back(static_cast<char>(port.read()));
  }
  return read;
}

}  // namespace

// The parser directly: it must be safe for an empty buffer, which Communication hands it for
// an empty line, and for out-of-range numbers.
TEST(SerialTest, ParserRefusesWhatIsNoCommandNumber) {
  Port();
  std::string const wrong_command{
      "Error=" + std::to_string(utl::to_underlying(error_message::ErrorType::kWrongCommand))};
  char const* invalid_commands[]{"",
                                 " ",
                                 "abc",
                                 "0",
                                 "-1",
                                 "18",
                                 "65537",
                                 "4294967297",
                                 "9999999999999999999999999999999999999999999999999",
                                 "-999999999999999999999999999999999999999999999999"};
  for (char const* command : invalid_commands) {
    Message message;
    for (char const* character{command}; *character != '\0'; ++character) {
      EXPECT_TRUE(message.AddChar(*character).IsOk()) << "the command fixture fits the buffer";
    }
    lines.clear();
    MsgCmdParser(message).Parse();
    EXPECT_TRUE((lines.size() == 1u) && (lines[0] == wrong_command))
        << "invalid command numbers are refused without overflow or wraparound: \"" << command
        << "\"";
  }
}

// The wire is served first, so a network client cannot starve it.
TEST(SerialTest, ServesTheWireFirst) {
  WordclockSerial& port{Port()};

  wordclock_platform::HardwarePort().Incoming = "AB";
  port.Inject("cd");
  std::string order;
  while (port.available()) {
    order.push_back(static_cast<char>(port.read()));
  }
  EXPECT_EQ(order, "ABcd") << "the UART is drained before the injected characters";
}

TEST(SerialTest, EmitsALinePerPrintln) {
  WordclockSerial& port{Port()};

  lines.clear();
  wordclock_platform::HardwarePort().Written.clear();
  port.print("Error=");
  port.print(4);
  EXPECT_TRUE(lines.empty()) << "print alone does not emit a line";
  port.println();
  EXPECT_TRUE((lines.size() == 1u) && (lines[0] == "Error=4"))
      << "println emits exactly the collected line";

  /* A newline printed as a character ends the line too - the firmware does that */
  lines.clear();
  port.print("Api");
  port.print('\n');
  EXPECT_TRUE((lines.size() == 1u) && (lines[0] == "Api"))
      << "a printed newline ends the line as println does";

  /* And it reaches the UART unchanged, which is what an attached console sees */
  EXPECT_NE(wordclock_platform::HardwarePort().Written.find("Error=4"), std::string::npos)
      << "the same output still goes to the wire";
}

// The real thing: an injected command must be parsed like a typed one.
TEST(SerialTest, ParsesAnInjectedCommandAsATypedOne) {
  WordclockSerial& port{Port()};
  Communication& communication{Communication::GetInstance()};

  lines.clear();
  wordclock_platform::HardwarePort().Written.clear();
  char const* command{"3 -B255\n"}; /* Terminated with kEndOfMessageChar, as on the wire */
  EXPECT_TRUE(port.Inject(command).IsOk()) << "a command fits the inject buffer";
  communication.Task(); /* Reads the characters */
  communication.Task(); /* Parses the complete message */
  EXPECT_FALSE(lines.empty()) << "the injected command produced an answer";
}

/*
 * The procedures that act now rather than at the next word change. What of them reaches the
 * wire is the answer, and it says which of the two happened: the display was free and the
 * procedure ran, or it was busy and the procedure stepped aside.
 */
TEST(SerialTest, AnswersWhatAProcedureDid) {
  EXPECT_EQ(AnswerTo("1 -P22\n"), "1 RpcId=22 Error=0") << "the clock refresh is carried out";
  EXPECT_EQ(AnswerTo("1 -P28\n"), "1 RpcId=28 Error=8")
      << "aborting with no overlay showing is refused";

  // Derived from the enumeration rather than written down: this used to name id 34, and
  // the day 34 became a procedure the check went on passing for a procedure that ran.
  char message[16];
  char expected[32];
  unsigned const past_the_last{MsgCmdRemoteProcedureCallParser::kNumberOfProcedures};

  snprintf(message, sizeof(message), "1 -P%u\n", past_the_last);
  snprintf(expected, sizeof(expected), "1 RpcId=%u Error=7", past_the_last);
  EXPECT_EQ(AnswerTo(message), std::string{expected}) << "an id past the last procedure is unknown";

  /*
   * The two procedures that need a network, on a host that has none. Refusing is the
   * whole point: answering Ok would tell a caller that the clock is on its way back
   * to a network it never had.
   */
  EXPECT_EQ(AnswerTo("1 -P32\n"), "1 RpcId=32 Error=8")
      << "resynchronising without a network is refused";
  EXPECT_EQ(AnswerTo("1 -P33\n"), "1 RpcId=33 Error=8")
      << "reconnecting without a configured network is refused";
}

/*
 * A number that cannot be read is answered, and the setting it was for is left as it was. Through
 * the colour command, whose answer shows what each of its three numbers holds after.
 */
TEST(SerialTest, AnswersANumberItCannotRead) {
  ASSERT_EQ(AnswerTo("2 -R10 -G20 -B30\n"), "2 R=10 G=20 B=30") << "a colour to start from";

  EXPECT_EQ(AnswerTo("2 -R256\n"), "2 Error=4:R R=10 G=20 B=30")
      << "a number past its type is out of bounds";
  EXPECT_EQ(AnswerTo("2 -R-1\n"), "2 Error=4:R R=10 G=20 B=30")
      << "so is a negative one for an unsigned option";
  EXPECT_EQ(AnswerTo("2 -R+3\n"), "2 Error=5:R R=10 G=20 B=30") << "a plus is no number";
  EXPECT_EQ(AnswerTo("2 -R 3\n"), "2 Error=5:R R=10 G=20 B=30") << "nor is a space before it";
}

TEST(SerialTest, SkipsWhatStandsOutsideAnOption) {
  ASSERT_EQ(AnswerTo("2 -R10 -G20 -B30\n"), "2 R=10 G=20 B=30") << "a colour to start from";

  EXPECT_EQ(AnswerTo("2 junk -B9 tail\n"), "2 R=10 G=20 B=9")
      << "the text around an option is skipped without an answer";
}

TEST(SerialTest, ReadsOptionsWithoutASpaceBetweenThem) {
  EXPECT_EQ(AnswerTo("2 -R1-G2-B3\n"), "2 R=1 G=2 B=3") << "each option begins at its -";
}

/*
 * The status command answers with values and takes none. Every field that has nothing behind
 * it comes back empty rather than as a zero that reads like a value - here the temperature,
 * with no chip on the bus, and the two network fields.
 *
 * The uptime is the one of them a host can produce, and the one case that counts it, so the
 * status reads no time before it. Driven through the counter's own task rather than by moving
 * millis(), which is the point of the change: nothing divides a millisecond count down any
 * more, so nothing wraps when that count does.
 */
TEST(SerialTest, AnswersTheStatus) {
  EXPECT_EQ(AnswerTo("12\n"), "12 V=" WORDCLOCK_VERSION " U=0 H=0 N=0 I=1 T= A= Q= M=0")
      << "the status answers every field, and the ones with no answer empty";
  EXPECT_EQ(AnswerTo("12 -V1\n"),
            "12 Error=3:V V=" WORDCLOCK_VERSION " U=0 H=0 N=0 I=1 T= A= Q= M=0")
      << "a value sent to a read-only field is refused as an unknown option";

  EXPECT_EQ(AnswerTo("00012\n").find("12 "), 0u) << "commands with leading zeroes remain decimal";
  EXPECT_EQ(AnswerTo("17\n").find("17 "), 0u) << "the highest command number is accepted";

  for (unsigned int second{0u}; second < 3u * 60u; second++) {
    Uptime::GetInstance().Task();
  }
  EXPECT_EQ(AnswerTo("12\n"), "12 V=" WORDCLOCK_VERSION " U=0 H=0 N=3 I=1 T= A= Q= M=0")
      << "the uptime is reported as days, hours and minutes";
}

/*
 * The network command, which is the one that used to be a reflash. What can be checked on a
 * host is the whole path except the radio: a pair goes in, the store keeps it, and the answer
 * names the network without ever carrying the pass phrase back.
 */
TEST(SerialTest, KeepsANetworkWithoutItsPassPhrase) {
  EXPECT_EQ(AnswerTo("13\n"), "13 S= Error=0") << "a clock with no network names none";
  EXPECT_EQ(AnswerTo("13 -SMyNetwork -Psecret\n"), "13 S=MyNetwork Error=0") << "a pair is taken";
  EXPECT_EQ(AnswerTo("13\n"), "13 S=MyNetwork Error=0")
      << "and is what the clock answers with afterwards";
  EXPECT_EQ(AnswerTo("13\n").find("secret"), std::string::npos)
      << "the pass phrase never comes back";
  EXPECT_EQ(AnswerTo("13 -SOther\n"), "13 S=MyNetwork Error=8") << "half a pair is refused";
  EXPECT_EQ(AnswerTo("13\n"), "13 S=MyNetwork Error=0") << "and leaves the stored one alone";

  /*
   * An option that ends the line is read with an empty argument, as any other. The parser
   * used to stop at the end of the line before it got to the argument, and these did nothing.
   */
  EXPECT_EQ(AnswerTo("13 -S -P\n"), "13 S= Error=0") << "13 -S -P forgets the network";
  EXPECT_EQ(AnswerTo("13 -SOpenNet -P\n"), "13 S=OpenNet Error=0")
      << "an empty pass phrase joins an open network";
  EXPECT_EQ(AnswerTo("13 -S -P\n"), "13 S= Error=0") << "and is forgotten again";
}

TEST(SerialTest, AnswersAMissingOrUnknownOption) {
  EXPECT_NE(AnswerTo("9 -A\n").find("Error=5:A"), std::string::npos)
      << "an option without its value at the end of the line is answered";

  // The character behind an unknown option is read again: it used to be skipped with it.
  std::string const answer{AnswerTo("9 -X-A3\n")};
  EXPECT_TRUE((answer.find("Error=3:X") != std::string::npos) &&
              (answer.find("A=3") != std::string::npos))
      << "an unknown option does not swallow the option behind it";
  AnswerTo("9 -A0\n");
}

// Command 17 answers what a new clock has, takes a time of the day, and refuses one that is none.
TEST(SerialTest, AnswersTheShowpieceOverlay) {
  Overlays::GetInstance().ResetToDefaults();

  EXPECT_EQ(AnswerTo("17\n"), "17 H=0 N=0 M=1 D=1 V=0 E=60 S=244 K=0 A=1")
      << "a new clock shows the fireworks at the turn of the year";
  EXPECT_EQ(AnswerTo("17 -M12 -D24 -H18 -N30 -K2 -A0\n"),
            "17 H=18 N=30 M=12 D=24 V=0 E=60 S=244 K=2 A=0")
      << "each option sets its field";
  EXPECT_EQ(AnswerTo("17 -H24 -N60 -E0 -K3\n"),
            "17 Error=4:H Error=4:N Error=4:E Error=4:K H=18 N=30 M=12 D=24 V=0 E=60 S=244 K=2 A=0")
      << "what is out of bounds is named and leaves the setting";
  EXPECT_EQ(AnswerTo("1 -P41\n"), "1 RpcId=41 Error=8") << "switched off, it is not shown";

  Overlays::GetInstance().ResetToDefaults();
}

/*
 * Command 16 clears the console password with an empty -P, the way back for a clock nobody
 * can log into, and only with it. The bare number asks: it cleared as well, and the panel
 * asks for every command it knows by its bare number, so opening the panel took the password
 * off the clock.
 */
TEST(SerialTest, ClearsTheConsolePasswordOnlyWhenAsked) {
  EXPECT_EQ(AnswerTo("16 -Psecret\n"), "16 A=1") << "a console password is set";
  EXPECT_EQ(AnswerTo("16\n"), "16 A=1") << "command 16 alone asks and leaves the password alone";
  EXPECT_EQ(AnswerTo("16 -P\n"), "16 A=0") << "an empty -P clears it, which is the way back in";
  EXPECT_EQ(AnswerTo("16\n"), "16 A=0") << "and the query says so afterwards";
}

// A refused -I sets no pixel: the index stayed at 0, and -S lit pixel 0.
TEST(SerialTest, SetsNoPixelForARefusedIndex) {
  AnswerTo("4 -I0 -S0\n");
  EXPECT_EQ(AnswerTo("4 -I300 -S1\n"), "4 Error=4:I I=0 S=0") << "a refused index sets no pixel";
}

// A font that is not one is answered rather than ignored.
TEST(SerialTest, AnswersAnOverlayFontOutOfRange) {
  EXPECT_NE(AnswerTo("5 -F9\n").find("Error=4:F"), std::string::npos)
      << "an overlay font out of range is answered";
}

/*
 * A line longer than the buffer is refused whole, with one error. It was answered with an
 * error per character dropped and then run cut short, here as the text of the text overlay.
 */
TEST(SerialTest, RefusesALineTooLongWhole) {
  WordclockSerial& port{Port()};
  Communication& communication{Communication::GetInstance()};

  std::string const too_long{"7 -T" + std::string(MESSAGE_LENGTH, 'a') + "\n"};
  lines.clear();
  port.Inject(utl::string_view{too_long.data(), too_long.size()});
  for (int tick{0}; tick < 8; tick++) {
    communication.Task();
  }
  EXPECT_TRUE((lines.size() == 1u) && (lines[0] == "Error=1"))
      << "a line too long is answered with one error";
  // Read to its end, before AnswerTo() empties the input: what was left would be the next line.
  EXPECT_EQ(port.available(), 0) << "and is read to its end";
  EXPECT_NE(AnswerTo("7\n").find("T= "), std::string::npos) << "and is not carried out";
}

TEST(SerialTest, RefusesAnInjectionItCannotTake) {
  WordclockSerial& port{Port()};

  /* Nothing to inject is refused as such, and not as a full buffer */
  EXPECT_EQ(port.Inject(utl::string_view{}), CommunicationError::kNoCharacters)
      << "an injection of no characters is refused";
  EXPECT_EQ(port.Inject(utl::string_view{"7\n", 0u}), CommunicationError::kNoCharacters)
      << "and so is one of a length of none";

  /* A full buffer refuses rather than overwriting a command in flight */
  std::string too_much(WordclockSerial::GetInjectCapacity() + 8u, 'x');
  EXPECT_EQ(port.Inject(utl::string_view{too_much.data(), too_much.size()}),
            CommunicationError::kBufferFull)
      << "an overlong injection is refused";
}

/*
 * A refused injection takes none of its characters: a part it kept, without the end of its
 * command, was read together with the command after it.
 */
TEST(SerialTest, TakesNoneOfARefusedInjection) {
  WordclockSerial& port{Port()};

  std::string const waiting(WordclockSerial::GetInjectCapacity() / 2u, 'w');
  std::string const refused(WordclockSerial::GetInjectCapacity() - waiting.size() + 1u, 'x');
  ASSERT_TRUE(port.Inject(utl::string_view{waiting.data(), waiting.size()}).IsOk())
      << "half the buffer is filled";
  EXPECT_EQ(port.Inject(utl::string_view{refused.data(), refused.size()}),
            CommunicationError::kBufferFull)
      << "an injection with no room for all of it is refused";
  EXPECT_EQ(ReadAll(port), waiting)
      << "and takes none of its characters, leaving those that waited before it";
}

// What fits exactly is taken: every place the input offers is used.
TEST(SerialTest, TakesAnInjectionThatFitsExactly) {
  WordclockSerial& port{Port()};

  std::string const waiting(WordclockSerial::GetInjectCapacity() / 2u, 'w');
  std::string const exactly(WordclockSerial::GetInjectCapacity() - waiting.size(), 'e');
  ASSERT_TRUE(port.Inject(utl::string_view{waiting.data(), waiting.size()}).IsOk())
      << "half the buffer is filled";
  EXPECT_TRUE(port.Inject(utl::string_view{exactly.data(), exactly.size()}).IsOk())
      << "an injection that fills the last free slot is taken";
  EXPECT_EQ(ReadAll(port), waiting + exactly) << "whole, behind what waited";
}
