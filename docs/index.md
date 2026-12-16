# Wordclock — a German word clock (Wortuhr)

A word clock that spells the time out in German words: an 11×10 grid of letters
on WS2812 LEDs, driven by one firmware that runs on an ESP32-S3, a Raspberry Pi
Pico 2 W (RP2350), an AVR128DA48 — and on a PC, where a simulator draws the
matrix in a window so the clock can be built and debugged without hardware.

![The simulator window, showing 16:20 as "ES IST ZEHN VOR HALB FÜNF"](images/simulator.png)

The window above shows 16:20, which German says as *zehn vor halb fünf* — ten
before half five, the kind of wording the word tables have to cover.

## Reference

- [Serial command reference](serial-commands.md) — every command the clock
  answers, over the serial port and over the web console alike.
- [Fonts](fonts.md) — the bitmap font table format, and how to regenerate one.
- [Light grid](light-grid/index.md) — the printed chamber grid between the strip and the front
  plate: the model, its STL, and why its dimensions are what they are.
- [Roadmap](roadmap.md) — what is still open, and what settles each item.
- [Comparison](comparison.md) — the other published word clocks this one was
  measured against, and where it ended up ahead.
- [Measured decisions](decisions.md) — a pattern that spanned the whole tree, and
  the build that decided it.

## Auf Deutsch

Eine Wortuhr, die die Zeit in deutschen Worten anzeigt: 11×10 Buchstaben,
WS2812-LEDs, Konfiguration per Handy über WLAN, Zeit über NTP, automatische
Helligkeit und Update over the air. Die Firmware läuft auf ESP32-S3, Raspberry
Pi Pico 2 W und AVR128DA48 — und im Simulator auf dem PC, ganz ohne Hardware.

## The code

The firmware, the three hardware backends, the simulator and the build
instructions are on GitHub: [theAndreas/Wordclock](https://github.com/theAndreas/Wordclock).
How its comments are written, and checked, is [Documenting the code](documentation.md).
How it is written beyond the template's rules is [Wordclock's conventions](conventions.md);
[Sizes in prose](sizes-in-prose.md) says how a size is written so that it stays true, and
[Looking at the web pages and the simulator](looking-at-the-ui.md) how a change to what the
clock shows is checked by looking at it.
The rules it is written by come from the template it is made from:
[Writing the code](coding-style.md), [Testing the code](testing.md),
[MISRA C++:2023](misra.md) and the profile of the [AVR](targets/avr.md).
