patch

The RP2350 hands a command from the web console to the parser through Utl's queue.

- **Commands from the web console:** a frame may carry 127 bytes, not 192, on the ESP32 and the
  RP2350 alike. A command longer than a line, 49 characters, is refused as before. A frame of 128
  to 192 bytes is now refused before it is read rather than answered with `Error=1`: the RP2350
  drops it without an answer, and the ESP32 closes the socket, which the console shows as a
  reconnect, as it did for a longer frame.
