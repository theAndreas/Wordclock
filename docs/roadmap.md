# Roadmap

What is still open, why it is worth doing, and what settles it. Ordered by what a
running clock gains, not by effort.

**Finished work is not here.** Its reasoning is at the code it explains — `Power.h`
carries the supply sequence, `ColorCycle.h` why the hue is not stored, `NightSwitch.h`
why the night acts on the crossing — which is where somebody changing that code will
read it, and where this file could only repeat it out of date. What is done is indexed
at the end, one line and a link each. The one measurement that no header owns is in
[decisions.md](decisions.md), and the projects this was measured against are in
[comparison.md](comparison.md).

## Next

### 1. A Bluetooth transport for the command set

A fourth consumer of a command set that already has three, so the parser and the
catalog would not move at all. ednieuw's clock does this over the Nordic UART service
with NimBLE, reachable from a phone and from a browser terminal, and the same
single-letter commands arrive over it as over the serial line.

What it is *not* is first-boot provisioning — that is settled with an access point, and
a clock already serving its console over WiFi gains nothing from a second way to do the
same thing. Its value is the clock **already on the wall**: no cable reaches it, and a
WiFi it can no longer join is exactly the fault that leaves no way in. Bluetooth answers
when the network does not.

It belongs on the platform seam rather than in the core, with the same honesty as the
power switch: the ESP32-S3 and the Pico 2 W have a radio, the AVR128DA48 has none, and
the simulator would have to fake one — so a backend that cannot do it says so rather
than being compiled out.

### 2. MQTT and Home Assistant discovery

The one feature of the comparison projects a user would notice missing: a clock that
dims with the rest of the house rather than on its own schedule. Both have it,
ednieuw's over the JSON light schema.

It fits the architecture better than its size suggests — another transport onto the
existing command set, like the Bluetooth item — but it is not free the way that one is:
it needs a broker to talk to, a reconnect policy for when the broker is the thing that
is down, and a discovery payload that has to keep agreeing with what Home Assistant
expects across its releases. That last part is the real cost, because it is upkeep
rather than work. Wanted, but after the Bluetooth transport, and only if the house it
joins actually runs a broker.

### 3. Ambilight

A second strip with its own colour and timer.

## Waiting on a board

Neither of these is settled by a build, and writing them before the hardware exists
would be guessing at what the measurement says.

- **Feed the ESP32's RMT channel by DMA.** Today the frame is refilled from the driver's
  interrupt, so the strip's timing depends on that interrupt being served: a block holds
  48 symbols, about 58 µs of output, and the part is running WiFi at the same time. A
  missed refill stalls the data line, and a WS2812 reads a long enough gap as the end of
  a frame — which shows up as a display latching a picture shifted by a pixel, the
  failure that reads like a wiring fault. `flags.with_dma` in
  [Pixels.cpp](../platform/esp32/src/Pixels.cpp) is the whole change, and it takes the
  deadline away rather than widening it. Two reasons it is not simply done: **only the S3
  can do it** — `SOC_RMT_SUPPORT_DMA` is absent on the classic ESP32, the S2, the C3 and
  the C6 — so it needs a case distinction rather than a flag, and `mem_block_symbols`
  stops meaning blocks and starts meaning a DMA buffer, so the constant beside it has to
  be reconsidered at the same time. Nothing in this backend has ever driven a strip, so
  the interrupt this would remove has never been observed missing a deadline: the honest
  order is a first board and an oscilloscope, then this.
- **Watch an OTA image being applied.** The upload handler and its five refusals are
  exercised on the host against stand-ins for LittleFS and PicoOTA, on both networked
  backends. What has not happened is a loader booting into something it was sent. Until
  it does, the feature is tested and not proven.

## Waiting on something outside the repository

**The install prompt needs `https`.** Chromium installs a page only from `https` or
`localhost`, and the clock is reached over plain `http` on a house's own network — so on
Android and on the desktop the manifest buys nothing today. iOS is not gated on the
scheme and installs; the development server answers on `localhost` and is the one place
the install can be tried. That also settles what not to add: a service worker needs the
same secure context, and offline is not what this page wants anyway, since a console
whose clock is unreachable has nothing to show.

## Loose ends in the code

What a move left as it was - onto Utl, or onto the template's coding style - each for a reason
that holds until the thing that settles it arrives. None changes what a running clock does.

**Some of the template's clang-tidy checks are off here for good, and their reasons want a
second look.** `.clang-tidy` turned each off with a reason when Wordclock came onto the template on
2026-11-13. The code has moved since - onto Utl, onto `utl::Bit`, braced initialization,
`-Wconversion` - and the template keeps every one of them on, so each reason is weighed again
against what the check finds now. Counted on 2026-12-07, each place once over every target, the
tests and the fuzzers:

- **On, and off in the one folder its reason lives in**, by a `.clang-tidy` there:
  bugprone-std-namespace-modification (65) and google-runtime-float (5) in the AVR's
  `include/stl/`, cppcoreguidelines-pro-type-union-access (11) in `platform/avr-dx/`, whose
  vendor header declares the 16-bit registers as unions, bugprone-suspicious-enum-usage (8) in
  `platform/simulator/`, which combines wxWidgets' flags, and google-runtime-int (14) as far as
  its names are Arduino's.
- **A change rather than a reason.** cert-err58-cpp with bugprone-throwing-static-initialization
  (7): the fonts' and the words' tables, which `noexcept` constructors may settle.
  bugprone-dynamic-static-initializers (55): every singleton's `GetInstance()`; the template
  turned it on in v0.10.0, and how its own singletons pass it decides how ours do.
  readability-use-std-min-max and readability-use-anyofallof (5 each): their reason, no
  `<algorithm>` on the AVR, falls once Utl offers `min()`, `max()`, `any_of()` and `all_of()`.
- **Off, for a reason that holds.** bugprone-easily-swappable-parameters (53),
  cppcoreguidelines-pro-type-reinterpret-cast (67), readability-redundant-casting (7, redundant
  only where an `int` has 16 bits), cppcoreguidelines-owning-memory (9, weighed again in #223),
  misc-include-cleaner (the include rule of CLAUDE.md) and misc-header-include-cycle (the
  frameworks' headers).

What settles each is the pull request that turns it on, or a reason in `.clang-tidy` that still
holds against what it finds. Those that found little or nothing are on again since #253 to #255,
each place fixed or reasoned where it is, and performance-enum-size since its enumerations are a
byte wide; the rest come after the checks that are off for now.

**Wordclock still writes some of what Utl offers.** The AVR's shims of `<limits>` and
`<type_traits>` in `platform/avr-dx/include/stl/` have no public counterpart there and stay, as
does the floating-point reader of `string_tools`. The rule in [CLAUDE.md](../CLAUDE.md) asks for
Utl's. What settles each is a build on the AVR beside the one before. The tables in `PROGMEM`
are read through `utl::flash_span` but two, which `flash_span` would hand out by value at a cost
in flash measured there: the clock's minute steps ([Clock.h](../src/Clock/Clock.h)) and the
fonts' glyphs ([Font.h](../src/Font/Font.h)).

**One folder still holds more than a dozen.** The template's coding style asks for a folder to be
split once it holds more than about a dozen files, or files of more than one module (F-13). The
animations' effects have a folder of their own, `src/Animation/Effects/`, and so have the overlay
parsers, `src/Communication/MessageParser/Overlay/`. `src/Communication/MessageParser/` itself still
holds seventeen files: a parser for each command beside the dispatcher, all of one module, so a
further cut would go by number rather than by kind. The classes of static functions are namespaces
since the move onto the template, as C-18 asks, but the fonts and the overlay parsers, which stay
classes as the rule allows for a template argument.

**The core's header is still called Arduino.h.** `src/` includes it where it needs one of
three things a target provides: a table or a text in flash (`PROGMEM`, `F()`, `memcpy_P`), the
console (`Serial`), and the `Print` that Utl's errors print through. A file that needs none of
them includes `<stdint.h>` instead, and `house-unused-core-include` keeps it so. The name is the
Arduino core's, though only the ESP32 and the RP2350 still build on one; on the AVR and in the
simulator the header is the whole of it, written here. A header of the platform's own name for
those three things would say what `src/` asks of a target, with each backend's `Arduino.h`
including the core where there is one. What keeps a file of that name in every backend is Utl,
which includes `<Arduino.h>` itself, so the AVR and the simulator would keep a thin one that
includes the new header. What settles it is the pull request that moves `src/` onto that header;
the console behind an interface of its own is a step after it, worth taking when a second
console, the Bluetooth transport above, asks for one.

**The web hosts refuse with the platform's error.** When the framework does not start the
web server, the ESP32's and the simulator's answer `SystemError::kRefused`; the RP2350's
cannot fail. The rule wants the module's own group, but a web group would today hold that
one code, at a header, a source and a name for each backend. It is worth its files when
there is a second thing to tell apart - a port already taken, say, beside a framework that
refused.

## An idea, not a plan

**A second language in the word tables.** The mechanism is half here already: four
German wordings switch at runtime through `Clock::ModeType`
([Clock.h](../src/Clock/Clock.h)), so "several ways to say the time, chosen
while running" is a solved problem. ESPWortuhr's shape is the one to copy — one header
per layout with a generated file collecting them, chosen from a dropdown.

What is German is deeper than the tables, though, and that is why this is an idea.
`display_words::WordIdType` names its entries `kFuenf`, which is cosmetic; the letter
grid in `display_characters` is not, because it *is* the front plate. A second language is
therefore a second front plate, and its size need not be 11×10 — which turns this from a
table into a layout abstraction, with the column and row counts becoming values instead
of the compile-time constants they are today. Worth doing when a second plate exists to
justify it; guessing at the abstraction beforehand would fix the wrong things. The
AVR128DA48 also has a say, since runtime-switchable layouts cost flash it may not have
to spare.

## Deliberately not planned

Weather reports, MP3 playback and alarms, and games on the display: the four things
wordclock24h grew over years, and none of them is a word clock.

An **IR receiver** is a different kind of no. A handset is a thing to lose, with a flat
battery when it is found and a line of sight to keep, in front of a clock that is on the
network anyway. What it was wanted for — control without a phone — is answered by a knob
on the case, which the increment and decrement procedures already serve.

## What is done

One line each, pointing at the code that carries the reasoning. The order is the order
it happened in.

| | Where the reasoning lives |
|---|---|
| **RPCs 22 to 30** — clock refresh, animation start and abort, the three overlays on demand, overlay abort, save and reset the settings | the RPC table in [serial-commands.md](serial-commands.md); the per-module `ResetToDefaults()` in [Animations.h](../src/Animation/Animations.h) and its siblings |
| **The temperature overlay**, reading a DS3231 on the bus the light sensor already runs | [OverlayTemperature.h](../src/Overlay/OverlayTemperature.h), [Temperature.h](../src/Temperature/Temperature.h) |
| **The degree sign**, appended by hand as glyph 102 and sent to the display only | *Adding a single glyph* in [fonts.md](fonts.md) |
| **Status command 12** — version, uptime, illuminance, temperature, address, link quality, free memory | the `read_only` flag in [message_catalog.h](../src/Communication/message_catalog.h), [Version.h](../src/Version/Version.h) |
| **RPCs 34 to 40** for a control with no display — animation next and previous, clock mode next, three toggles, colour reset | [Animations.h](../src/Animation/Animations.h), [DisplayManager.h](../src/DisplayManager/DisplayManager.h) |
| **Platform hooks** — `System.h`, procedures 31 to 33, and the four fields only a backend knows | the [platform contract](../platform/avr-dx/README.md) |
| **Cutting the strip's supply**, ids 20 and 21 against the WC MiniDev Shield v5 | [Power.h](../src/Power/Power.h), and the hardware end in the [ESP32 notes](../platform/esp32/README.md#switching-the-strips-supply) |
| **The night switch**, which is what turns that into something a clock uses on its own | [NightSwitch.h](../src/NightSwitch/NightSwitch.h) |
| **WiFi provisioning** — credentials in NVS, command 13, an access point when there are none | [web/README.md](../web/README.md) |
| **The panel and the console** — six task pages at `/`, the generated command groups at `/console` | [web/README.md](../web/README.md) |
| **OTA update** on both networked backends, `POST /update`, and command 16's password in front of every route | the two backends' READMEs |
| **An RTC with a battery**, keeping UTC and never overwriting a clock SNTP has set | [RealTimeClock.cpp](../platform/arduino/src/RealTimeClock.cpp) |
| **Colour animations** — a hue cycle that is a level of its own rather than a write to the colour | [ColorCycle.h](../src/ColorCycle/ColorCycle.h) |
| **The overlay configuration is stored**, all three slots, the text as a fixed field | [persistence.h](../src/Persistence/persistence.h) |
| **An installable console**, with the limit above as the more interesting half of the answer | [manifest.webmanifest](../web/manifest.webmanifest), [web/README.md](../web/README.md) |
| **One accessor per operation, and both check** — the `*Fast` twins are gone | the [platform contract](../platform/avr-dx/README.md), measured in [decisions.md](decisions.md#the-fast-accessor-pair) |
| **A coverage report** on every pull request, all three test suites together; a minimum since Wordclock came onto the template | [coverage.sh](../tools/coverage.sh) |
| **The sanitizers and one warning list** — ASan and UBSan over every suite; every build of ours compiles with the same warnings, `-Wconversion` among them | [warnings.txt](../platform/warnings.txt), the sanitizers job in [static-analysis.yml](../.github/workflows/static-analysis.yml) |
| **Fuzzing** the two ways data from outside reaches the firmware: a command line and a stored settings blob | [the fuzzers](../test/fuzz/) |
| **No heap on the AVR, and its stack is checked** against the RAM it has, on every build | [avr_stack.py](../tools/lib/stack/avr_stack.py), the [AVR notes](../platform/avr-dx/README.md) |
| **The host builds again with clang**, the backends' host suites included | the clang job in [ci.yml](../.github/workflows/ci.yml) |
| **The scripts are read**: shellcheck over the shell scripts, pyflakes' checks over the Python ones, actionlint over the workflows | [pyproject.toml](../pyproject.toml), [.github/actionlint.yaml](../.github/actionlint.yaml), the scripts job in [static-analysis.yml](../.github/workflows/static-analysis.yml) |
| **One pinned environment for the Python tools** — PlatformIO, Playwright, ruff, actionlint — the same in the dev container and in CI | [pyproject.toml](../pyproject.toml) and `uv.lock`, the [uv-sync action](../.github/actions/uv-sync/action.yml) |
| **One way in** — a preset for every CMake build, and a Makefile over them and everything else: `make check` is what CI runs, and the workflows call nothing but its targets | [Makefile](../Makefile), [CMakePresets.json](../CMakePresets.json) |
| **The pins update themselves** — Dependabot for the actions, `uv.lock` and `package-lock.json`, weekly, a week after a release; what it cannot read is named there | [dependabot.yml](../.github/dependabot.yml) |
| **The two web pages are linted** — html-validate and eslint; the first run found both pages without a doctype, in quirks mode in every browser | [.htmlvalidate.mjs](../.htmlvalidate.mjs), [eslint.config.mjs](../eslint.config.mjs) |
| **Every failure says why** — Utl's `Status` and `Result` with a group of codes per module, in place of a bare ok or not ok | *Errors* in [CLAUDE.md](../CLAUDE.md) |
