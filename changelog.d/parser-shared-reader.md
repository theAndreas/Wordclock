patch

The command parsers read their options through one shared reader, which makes the firmware smaller.

- **Flash:** every command parser used to carry its own copy of the code that reads its options.
  They share one now: 2.6 KiB less on the AVR, 3 KiB less on the RP2350 and the ESP32.
  The answers are the same, error answers included.
