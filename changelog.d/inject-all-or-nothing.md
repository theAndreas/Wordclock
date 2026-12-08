patch

A command from the web console reaches the parser whole or not at all, and the ESP32 clears a
console password that is not set without an error.

- **Commands from the web console:** on the ESP32 and the RP2350, a command that found the input
  buffer short of room went in as far as it fitted, and the part was read together with the
  command after it, which then parsed as neither. A command and its end now go in together, or
  the command is dropped whole.
- **Console password on the ESP32:** clearing it while none was stored answered that it was not
  stored. It is Ok now, as on the RP2350.
- **Injected input:** the console's reader took the buffer's index without the ordering that
  makes the characters before it visible on the other core, so on the ESP32-S3 it could read a
  slot before the web server's write reached it. It takes the index the way the writer releases
  it now.
