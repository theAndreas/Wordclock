patch

The firmware reads its commands from a console of its own rather than from Arduino's `Serial`,
which leaves room for a second one, such as Bluetooth.

- **Console:** each backend binds the console to its port, the serial port and on the ESP32 and the
  RP2350 the web socket beside it. The answers are the same; the AVR image grows by 20 bytes of
  flash.
