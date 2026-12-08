# Shared backend tests

The host-test cases that are not about any one platform. Both the ESP32 and the RP2350
harness compile these against their own backend and their own stand-ins, so what they pin
down is checked twice over on two different frameworks — and written down once.

```
platform/test/
└── cases/
    ├── bh1750_test.cpp         what the light sensor refuses, and a sensor that does not answer
    ├── ds3231_test.cpp         the clock chip in both directions
    ├── power_switch_test.cpp   the supply switch on a board built without one
    └── serial_test.cpp         a command's path from a socket into the parser and back
```

The rule for what belongs here is simple and worth keeping: **a case belongs here when its
own source names neither platform.** These reach the backend only through `Wire`,
`WordclockSerial` and `PowerSwitch`, each of which every backend provides under the same name — so
the case reads the same whichever one is underneath.

`frame_test.cpp` and `web_test.cpp` fail that test and stay with their platforms. The first
compares against a byte array on one and a word array on the other, because that is the
shape each peripheral reads; the second drives a C API on one and an object on the other.
Making either of them platform-independent would mean an abstraction over the difference
that the difference is the point of.

## Running them

There is no runner here. Each platform's `test/run.sh` compiles these alongside its own
cases and links them against its own backend:

```bash
platform/esp32/test/run.sh
platform/rp2350/test/run.sh
```

A case added here is therefore built by both, and one that only compiles against one of
them breaks the other's job in CI rather than going unnoticed.

The cases are GoogleTest's, as the core's are, and each binary is linked with its `main()`. A
binary runs every case of its file in one process, so a case sets up what it reads rather than
trusting the one before it: the serial cases empty the port's input first, the web cases start
the server and close a client they opened. `--gtest_shuffle` runs them in another order, which
is how a case that leans on another is found.
