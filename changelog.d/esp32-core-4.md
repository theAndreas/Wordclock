patch

The ESP32 firmware is built with Arduino core 4.0 and its ESP-IDF 6.1, in place of core 3, and
still compiled as C++17.

- **ESP32:** no change to what the clock does; the core underneath is the newer one. It has not
  run on a board yet, as no ESP32 build has.
