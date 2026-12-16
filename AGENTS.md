# Wordclock: for a coding agent

A German word clock firmware: its portable code in `src/`, tested on the host, and what each
target needs in `platform/<name>/`; C++17, on the AVR `gnu++17`, with Utl in place of the
standard library. This project builds and checks it on the host by GCC and clang, the
simulator among it, for the AVR128DA48 through CMake and avr-gcc, and for the ESP32-S3 and the
RP2350 through PlatformIO.

## Before writing code, read

- [The project's own notes](#the-projects-own-notes) at the end of this file: Wordclock's
  conventions, where it departs from the rules below, its layout, how it is built and how a
  change is delivered.
- [docs/coding-style.md](docs/coding-style.md): how the code is written. Every rule has an id;
  name it where you deviate, in the `NOLINT` or in the comment that gives the reason.
- [docs/documentation.md](docs/documentation.md): how a comment and a Doxygen block are written.
  Everything a platform can use is documented.
- [docs/testing.md](docs/testing.md): which kind of test proves what, and how a test is named
  and written.
- [docs/targets/avr.md](docs/targets/avr.md): what holds on the AVR only, beyond the rules
  that hold for every target.
- [docs/misra.md](docs/misra.md): which rule of MISRA C++:2023 a check covers, and which only a
  review.

They hold without exception, but where a note of the project's own, at the end of this file,
names a rule by its id and gives the reason to depart from it. Where they and your habits
differ, they win.

## How to work

**Quality before speed.** A change that is right and small is worth more than one that is
large and quick. Read the code you change and what calls it before you write; check what you
assume, as an API, a signature or a size, instead of guessing; run every check, not the first;
and where a decision is not yours to make, or the rules leave it open, ask rather than pick.

1. **A test first.** Write the test of the behaviour, see it fail, then write the code.
2. **Small steps.** One concern per change; what you find on the way is a note in your answer,
   not a change of its own.
   A commit holds one concern, and its message says what changed and why.
   Neither a commit nor a pull request, a review, an issue or a release names an AI agent as
   author or helper: no co-author trailer, no "Generated with" line, no agent's git identity
   (`no-ai-attribution`, which `grimoire.toml` declares).
   A pull request's description says what changes for whoever runs the clock, why, and how it
   was checked; not the code: no function names, no walk through the files, no snippets. The
   diff shows those. "Delivering a change" below says how long and what goes on a branch.
3. **Only what was asked.** No refactoring, renaming or reformatting of code you were not asked
   to touch.

After every step:

```bash
make lint      # clang-format, cpplint, shellcheck, actionlint, ruff: seconds
make tidy      # clang-tidy, for the host and the board
make unit      # the unit tests on the host, in seconds
make tests     # all tests on the host
```

`make fmt` formats the code, the Doxygen blocks and the capital of each comment in place.

## Never

- **Nothing written anew that exists already**: look in the project first, then the standard
  library where every target has it, then the library like it that the project uses, as the
  ETL or Utl (M-3). Only what none has is written, once and for reuse, in a module folder of its
  own with its test; say in your answer what you wrote and why nothing existing would do.
- **No heap, no exceptions, no RTTI**: no `new`, `malloc`, `throw`, `try`, `dynamic_cast`,
  `typeid` (M-1, M-2).
- **No blocking and no `float` without its reason**: no busy wait in the library, no `double`
  at all (H-1, H-7). An interrupt's shared data is read atomically (H-6).
- **No long expressions**: split a computation or a condition into named steps (T-18).
- **No invented API.** A function of a library is used only if you have
  seen its declaration.
- **No code for later**: no unused parameter, function, overload or option "in case", no
  `TODO`, no commented-out code.
- **No comment that repeats the code.** A comment says why, documentation.md says how.
- **No test weakened to pass**: a failing test is fixed in the code, unless the test is wrong,
  and then you say why in your answer.
- **No check silenced to pass**: no `NOLINT`, `#pragma` or change of `.clang-tidy`,
  `.clang-format`, `CPPLINT.cfg`, the `Makefile` or the CMake files to make a finding go away.
  Where a finding is wrong, suppress it for the one line, naming the check, the rule of
  coding-style.md and the reason (S-1), and say so in your answer.
- **No change to the template's files** (below) unless asked.

## Done

A change is done when all of these hold, not when it compiles:

- `make check` passes: it is what CI runs, all of it.
- Every line, branch and condition the change adds is reached by a test: `make coverage` fails
  otherwise and lists the lines missed per file.
- What a platform can use is documented (documentation.md), and `make docs` passes.
- Every size the documentation states is what the build measures: `make documented-sizes` after
  `make examples`, and "Sizes in prose" below for a sentence with a size in it.
- Each rule of `tools/stack.toml`, if there is one, still holds: where `make stack` finds that a
  rule cuts other calls than `tools/stack_cuts.txt` lists, read its reason against the changed
  programs, and only where it holds, `make stack FIX=1`; where it does not, change the rule.
- What a user of the firmware notices is in an entry of `changelog.d/`: a file of its own, named
  after the branch with `-` for `/`, not a change to `CHANGELOG.md`, which only a release writes
  (`make changelog`). `tools/changelog.py` says how it is written.
- Your answer names every rule you deviated from, and why.

Before a pull request that adds or changes behaviour, and before further commits of new
behaviour to one that is open, the change is reviewed by a reviewer who has not seen how it came
about: the skill `implementation-loop` and its agent `fresh-reviewer`, which `grimoire.toml`
declares and `make setup` installs, in a subagent or a new session. Give it the task, its
acceptance criteria and the base branch, not your reasoning, so that its reading is its own; it
holds the change against this file, "Done" above among it, and the rules in `docs/`.
Fix each real finding before you open the pull request or push the commits; your answer says
what the review found, what you fixed, and what you left, with the reason. A change without new
behaviour, as a refactoring, a formatting or the documentation alone, needs no review; your
answer says that it had none, and why.

## Where things are

| What | Where |
|---|---|
| The firmware | `src/`, a folder per module, portable; `platform/<name>/` what a target needs, its `main()` among it |
| Tests | `test/`, GoogleTest on the host, of what `src/` computes; `platform/test/` and each backend's `test/`, its host suite against stand-ins |
| The two web pages | `web/`, served by both networked backends and by the simulator |
| The project's settings | `tools/project.sh` (targets, variants, hooks), `tools/project.mk` (own targets) |
| The scripts behind `make` | `tools/`; `tools/README.md` says what each is, and when a script is shell or Python |
| A library the project depends on | A git submodule, in `extern/<Name>/`; its headers included as a system's, `SYSTEM` in CMake or `-isystem`, so that the warnings, clang-tidy and cppcheck do not read another's code by this project's rules. A public repository, or one on the same host by a relative URL: CI checks out with its own token, which reads no other private repository. `make setup` checks out one that a clone left empty |

`.clang-tidy`, `.clang-format`, `CPPLINT.cfg`, the `Makefile`, `tools/`, `.github/`,
`grimoire.toml` and `grimoire.lock` come from the template and are updated by `copier update`.
Change them only when asked; a project's own exception goes at the end of a list, with its
reason.

A note below departs from `docs/` only as a `NOLINT` departs from a check (S-1): it names the
rule by its id and says why the project departs from it, as "F-3: the files keep their names,
as a platform includes them by these". A note that asks for what a rule forbids and names no id
is no exception: the rule holds. Follow the rule, and say in your answer which note goes against
it, so that the note is given its id and reason or is taken out.

## The project's own notes

<!-- What an agent has to know of this project beyond the template: its design, its terms, what
     not to touch. The template wrote this section once; an update keeps what is added here.
     Every session and every review loads this file whole, so it keeps what most tasks need, the
     exceptions to a rule by its id, and a table of which document to read when; a longer note
     lies in a document of its own in docs/. -->

### Code conventions

These are observed throughout the existing code — follow them rather than
reformatting to a different taste. The layout itself is clang-format's: `.clang-format` is
Google's style with `const` right of what it qualifies, at 100 columns.

The rules every project made from the template follows, each with an id that a `NOLINT` or a
review names, are in [docs/coding-style.md](docs/coding-style.md), with
[docs/testing.md](docs/testing.md) and [docs/misra.md](docs/misra.md) beside it. They come from
the template, and `copier update` keeps them current; the conventions below are Wordclock's.
`docs/targets/avr.md` is the profile of the AVR128DA48. Wordclock departs from them here:

- **TS-5:** the tests of the simulator's stand-ins, its pixels, port, web host and web socket,
  lie in `test/unit/simulator/`, after `platform/simulator/`, as their headers are not in `src/`.
- **TS-2:** no case of `test/compile_fail/` yet.
- **F-12:** each backend keeps its headers in `platform/<backend>/include/`, apart from its
  sources, as the include path is what picks the backend.
- **F-13:** `src/Animation/Effects/` holds every animation effect, a header and a source each,
  past the dozen files the rule allows. They are all of one kind, so a cut would go by number
  rather than by kind, and a reader looks for an effect by its name, not by a group.
- **FN-16:** a column and its row, the channels of a colour, the parts of a date and a time
  keep `uint8_t` each rather than a type: their order is the one everybody writes, and
  `.clang-tidy` leaves those names out of `bugprone-easily-swappable-parameters`.

#### Prefer small functions

Split an expression into named steps instead of leaving a block of inline
arithmetic. A step whose name explains it is worth a function even when it is
called exactly once, and the name then carries the meaning that a comment would
otherwise have to.

A helper of one expression lives in the class body in the header:

```cpp
static constexpr ColorType DimmColor(ColorType color, uint8_t brightness) {
  return static_cast<ColorType>(
      utl::Bit<unsigned>::ShiftDown(static_cast<unsigned>(color) * (brightness + 1u), 8u));
}
```

`static` when the helper does not touch members, `constexpr` on top of that when
the body allows it — a helper calling a non-`constexpr` function (or `std::sqrt`)
stays plain `static`. The caller then reads as a pipeline:

```cpp
uint8_t const level{ToLevel(GetWeightedIntensity(GetIntensity(pixel)))};
```

#### Header and source

A header includes what its declarations need, not what its bodies need. A body that
would pull a header in only for itself is defined in the `.cpp`, and so is anything
with more to it than a line or two — a state machine, a `Task()`, an `#if` ladder.
What stays in the class body:

- a template, because every caller has to see it — unless it is private and only the
  class's own `.cpp` instantiates it, as `Overlays::ShowNow`;
- a `constexpr` function, such as the helper above;
- the singleton's `GetInstance()`;
- an accessor: one statement on what the header has to declare anyway.

Inlining is not a reason to keep a body in the header. The AVR image is linked with
`-flto` and inlines across sources as readily as within one, and what a body costs
there is decided by the inliner, not by the file it is written in. What the header
does cost is every file that includes it: `DisplayManager.h` used to drag
`Animations.h`, `Overlays.h` and the clock into every one of its includers for four
private helpers.

A header with one includer is the exception. The command parsers' headers are each
included by `MsgCmdParser.cpp` and nothing else, so their bodies cost no other file an
include, and a source per parser would only add files: such a header keeps its bodies,
and gives them up when a second file includes it.

Moving a body moves its includes, and a file that leaned on one of them breaks only
once that include is gone. `make headers` - the template's `tools/self_contained_headers.py` -
compiles every header as the only include of an empty file, by each target's compiler and the
host's.

A source may lean on what its own header includes, as Google's rule allows, and includes
everything else it names itself: an animation that walks `display_words` includes
`display_words.h` rather than taking it through `Animation.h` and `Display.h`. That is
also why `misc-include-cleaner` stays off; `.clang-tidy` says what it would report.

#### Utl before your own

What Utl offers is used, not written again here. Before a helper, a container, a conversion or a
read of a table in flash is written, look at the list at the top of Utl's README
(`extern/Utl/README.md`): its errors, `to_underlying()`, `to_chars()` and `from_chars()`, `Bit`,
`flash_span` for a table in `PROGMEM`. A version of this project's own needs a reason Utl's cannot
meet, written beside it - a measured cost, as the fonts' out parameter gives one, not a taste.
Code older than the part of Utl it duplicates moves onto it as the roadmap lists.

#### Naming

Google's names, the same as in MaxMatrix and Utl, and checked: `.clang-tidy` runs
`readability-identifier-naming`, so a name that breaks them fails the static-analysis job.

- Types, functions and methods `CamelCase`; `Get`/`Set` for accessors, `To` for
  conversions (`ToIndex`, `ToLevel`), `Is` for predicates (`IsIndexValid`, `IsAnimationValid`).
- Variables, parameters and public members `lower_case`; a private or protected member
  ends in `_` (`brightness_`). A setter's parameter is therefore the plain name -
  `SetBrightness(uint8_t brightness)` assigning `brightness_` - with no prefix to tell them apart.
- Constants and enumerators `k` plus `CamelCase` (`kUnlitLevel`, `WordIdType::kEs`). The
  enumerations are `enum class`, so an enumerator is named without its type's word and
  turns into a number only through `utl::to_underlying()`. A count that sizes arrays or bounds
  loops stays the enumeration's last enumerator - so the compiler keeps counting, behind
  `#if`s too - and is offered beside it as a number: `static constexpr uint8_t
  kNumberOfWords{static_cast<uint8_t>(WordIdType::kNumberOfWords)}`.
- A name that belongs to someone else keeps its spelling and says so with a
  `NOLINT(readability-identifier-naming)` where it is declared: Arduino's `Serial` and
  `millis()`, the frameworks the host tests stub.
- The check does not see a name used inside a macro body: it neither renames nor
  reports it. Grep for the old spelling after renaming anything a macro reaches.

#### Errors

A function that can fail says why, through Utl's errors (extern/Utl, its README's "Errors"):

- **Nothing to return but whether it worked:** `utl::Status`, ok or an error.
- **A small value, some four bytes at most:** `utl::Result<T>`, the value or an error.
- **A large value, a glyph or a row of a table:** an out parameter and a `utl::Status`. A
  `utl::Result` is an object of its own that has to get back to the caller; for the fonts' glyphs
  that was 290 bytes of flash against 30, and neither filling it in place nor a union in it won
  much of that back (`Font.h`).

The error is a code of a group. Utl's own where it fits - `utl::IndexError::kOutOfRange` for a
position off the grid, the strip or a table - and otherwise the group of the module, an
`enum class <Module>Error : uint8_t` in `<Module>Error.h` beside the module's header, ending in
`kCount`, with its name and its `utl::ErrorTable` defined once in `<Module>Error.cpp`, as Utl's
README defines one. No texts: an error prints as `group: code`, and the wire protocol has codes of
its own, `error_message::ErrorType`.

A function checks what it was given once, before it does anything, and then does not collect
the results of steps that can no longer fail: a shift of one row that has checked the row writes
pixels that lie on the grid, and asks none of them. A function that cannot fail at all - a shift
of the whole display, clearing every word - returns nothing. Collecting a `utl::Status` per pixel
cost the shifts and the word writers some 500 bytes of flash, for errors that could not happen.

A question with one obvious no answers a `bool`: whether a lookup found what it looked for, whether
a stepper has a next step, whether a frame is whole yet. There is no second reason for the caller to
tell apart, so a group would only name the `false` - the parameter parser's lookup, the web socket's
decoder and the animations' steppers are such.

A getter with an unchecked twin of the same parameters, which returns false or 0 off the grid,
names its checked form `...At`, as `at()` is the checked access of `std::array` and Utl:
`GetPixel(column, row)` and `GetPixelAt(column, row)`.

A `\return` says what comes back and each error by its code: `Ok, or utl::IndexError::kOutOfRange
if ...`.

#### Constants

Class-internal constants are `static constexpr`, not `#define`:

```cpp
static constexpr uint8_t kUnlitLevel{192u};
```

`#define` is reserved for the configuration macros at the top of a header, which
are named after the module (`PIXELS_NUMBER_OF_LEDS`, `PIXELS_SUPPORT_DIMMING`). They stand
between a `NOLINTBEGIN(cppcoreguidelines-macro-usage)` and its `NOLINTEND`, with the line that
says why above them; the check reports every other macro that declares a constant, so a constant
of the code written as one does not get in. A macro that has to be one for another reason - it
pastes tokens, gives several initializers, or an `#if` asks for it - says so in a `NOLINT` of its
own.

#### Comments

Comments say *why*, not what — the reasoning that is not recoverable from the
code, such as which alternative was rejected and what went wrong with it. Keep a
comment attached to the function whose behaviour it explains.

Two kinds, as in Utl and MaxMatrix: a Doxygen block `/*! ... */` above a declaration
in the header, for whoever calls it, and a comment on the implementation, `//` for one
or two lines and `/* ... */` with a ` * ` on every line from three. Every file starts
with the copyright, an SPDX line and a `\file` block. What a block holds, and how
`make docs` and `-Wdocumentation` check it, is
[docs/documentation.md](docs/documentation.md).

### Layout

- `src/` — the platform-independent clock, a folder per module, shared by every target.
- `test/` — the core's tests and fuzzers, built with the simulator's backend. The tests are
  GoogleTest's, in the levels of docs/testing.md, a program per level: the unit tests, and
  the multi-unit tests of the order of the tasks within a tick. ctest runs each in a process
  of its own, and each program once more whole, in any order with `--gtest_shuffle`. So a
  case sets up what it reads rather than trusting the singletons to be as a fresh start or
  another case left them, and one that reads what reaches the strip starts from
  `StartFromADefaultDisplay()` in `test/support/clock_face.h`.
- `extern/Utl/` — [Utl](https://github.com/theAndreas/Utl), the small standard library the
  firmware builds on, as a git submodule pinned to a release. The CMake builds and the host
  suites compile its sources with the firmware's flags and include its headers as a system's;
  PlatformIO takes it as a library, with `build_flags` but not `build_src_flags`, and the core's
  `Arduino.h`. Neither the warnings, clang-tidy nor cppcheck judge its code by this project's
  rules. A clone without `--recursive` gets it with `git submodule update --init --recursive`,
  the dev container when it is created.
- `platform/simulator/` — wxWidgets stand-ins for the hardware (pixel matrix,
  light sensor, Arduino `Serial`), mirroring the hardware classes' public API.
- `.devcontainer/` — one `Dockerfile` plus a `devcontainer.json` per host
  (`linux` for X11, `wslg` for WSL2); shared editor settings live in the local
  `shared/` feature.

### Build

```bash
cmake --preset default
cmake --build --preset default       # -> build/host/bin/Wordclock
cmake --workflow --preset default  # configure, build and run the tests in one
```

`cmake --list-presets=all` names the others - `avr`, `clang`, `cxx20`, `clang-cxx20`, `sanitize`,
`coverage`, `fuzz` and the `ci-` variants, which are the same with warnings as errors.

Everything else - the analysers, the host suites, the PlatformIO builds, the web smoke test -
is a target of the `Makefile`, which is the template's, or of `tools/project.mk`, which holds
Wordclock's own and which the Makefile includes; `make` lists them all. Every workflow step
that builds or checks something is `make <target>` and nothing else, so a flag belongs in
`CMakePresets.json` and a command in `tools/project.mk`, never in a workflow; the reason for a
command is written beside it there. Before pushing, run the targets of what changed - `make
lint` takes seconds, `make check` is all of CI and takes minutes, most of them PlatformIO.

### Delivering a change

Anything more than a trivial fix goes on a branch and arrives as a pull request, rather
than as a commit on `main`. `gh` is in the dev container for that, so opening one costs
a command:

```bash
git switch -c <branch>
# commit there, then
git push -u origin <branch>
gh pr create --title "<what it does>" --body-file <the short body below>
```

A stale line in a document, a typo, a comment that no longer matches its code — those may
still go straight to `main`. Anything that changes behaviour does not.

The pull request body is short, some fifty to a hundred and twenty words in a few short
sections: what changes, why, and how it was checked, with what was measured in a sentence -
flash on the AVR, the targets built. Not the code: no function, class or file names, no walk
through the commits, no alternatives weighed, no list of the cases made to fail on purpose.
Those belong in the commit messages, which a reviewer reads beside the diff, and that is also
why the body is not `--fill`ed from them.

### Sizes in prose

Every size written in this repository has been wrong at least once, always the same way: the
code grew and the sentence did not. So a number that describes **the artefact as it is now**
is enforced rather than remembered — `tools/documented_image_sizes.py` compares the documentation
against a build, the firmware job of wordclock.yml runs it for every target, and `--fix` writes the
measured values in. One flag per target, and a target left out is simply skipped:

```bash
tools/documented_image_sizes.py --elf build-avr/programs/Wordclock.elf        # check
tools/documented_image_sizes.py --elf build-avr/programs/Wordclock.elf --fix  # write
tools/documented_image_sizes.py --rp2350-elf platform/rp2350/.pio/build/wordclock/firmware.elf
tools/documented_image_sizes.py --esp32-bin  platform/esp32/.pio/build/wordclock/firmware.bin \
                          --esp32-elf  platform/esp32/.pio/build/wordclock/firmware.elf
```

The ESP32 takes two paths because its flash figure is the size of `firmware.bin` while its
RAM figure comes off the ELF. That is not an inconsistency to tidy away: adding the S3's
sections up counts `.ext_ram.dummy` and two other padding sections as real, which is more
than a megabyte that is not in the image.

What may be enforced is decided by **what the number is a property of**. The two pages'
sizes are exact, because nothing but this repository's own bytes decides them. The AVR image
is a percentage with a point of slack, because the byte count belongs to the compiler in front
of you: 48 346 here, 48 152 in CI, for the same source - the first version of the script
pinned the byte count and duly failed on CI.

Adding a sentence with a size in it means adding a check to that script, or writing the
sentence so it needs none. Two kinds of number deliberately have none:

- **A size that describes a past change** — "82 bytes of flash for the night switch" — is
  history. It was true when it was measured and updating it would make it a lie.
- **A comparative claim** is written as the difference and not as both absolutes: "`-flto` is
  worth 10 KiB" needs no second build to stay true, where "58 778 bytes without it" would.

### Looking at the two web pages

`web/app.html` — the **panel**, served at `/` — and `web/index.html` — the **console**, at
`/console` — are what a clock hands out to a browser, and unlike the wx window below they can
be **driven**: clicks, typing and file pickers all work. The dev
container ships Playwright with its own Chromium for that — `apt` on this base offers only a
snap stub, which does not run in a container. It is headless, so none of the display
plumbing the next section works around applies here.

```bash
# Playwright from the tool environment, at uv.lock's version; its browser is the image's
uv run python shot.py
```

They need the firmware behind them, and **the simulator is it**: `./build/host/bin/Wordclock`
answers `http://localhost:8080/` — the panel at `/`, the console at `/console`, `/commands`,
`/display`, the web socket and an honest `/update` that installs nothing. It is started the
way the section below starts the window, `( ... &)` inside the call, and killed with
`pkill -x Wordclock`; the same X11 rules apply, because it is the same binary.

Four things have to line up, and each fails as a timeout that says nothing:

1. **Never wait for `networkidle`.** Both pages hold a web socket open, so neither ever goes
   idle and `page.goto` dies at its 30 s timeout. Use `wait_until="load"`, then wait for
   `#plate:not([hidden])` on the panel or `#panel:not([hidden])` on the console: that selector
   appearing *is* `/display` having answered. The very first load after the server starts can
   miss even a 20 s wait on that selector and every load after it be instant — retry once
   before reading anything into it, the way the MIT-SHM error below is retried.
2. **The header reads "connected"**, so a wait for the absence of "connecting" matches it and
   never fires. Wait on the plate, or on `.lit` inside it for the first frame off the socket.
3. **Waiting for the plate is not waiting for the values.** The letters come from `/display`
   and every field from the catalog and then a round of answers over the socket, so a script
   that reads a slider a second after the plate appeared reads its unfilled default — 128 for
   a range, black for a colour. Two seconds is enough here; better still, wait for the field
   to hold something.
4. **Give it a real width.** The panel is a two-column desktop layout above 960 px and one
   column below, the console above 800, and the phone case is the one they exist for — 390 px
   is worth checking before 1280.

```python
page = browser.new_page(viewport={"width": 390, "height": 900}, color_scheme="dark")
page.goto(URL, wait_until="load")
page.wait_for_selector("#plate:not([hidden])", timeout=20000)   # "#panel" on the console
page.wait_for_timeout(2000)                                     # the answers, see 4 above
page.screenshot(path="shot.png", full_page=True)
```

Two things it is good for beyond a screenshot. **Measuring**, which is how the layout bugs
were found rather than by looking: `scrollWidth > clientWidth` per element finds what
overflows its card, and a page that scrolls sideways at 390 px is a bug however good it
looks. And **behaviour that needs input** — `set_input_files` on the update panel's picker
plus a click on Install exercises the whole upload, both answers included.

The first of them runs on every pull request: `make web`, which is `tools/web_smoke.py
build/host/bin/Wordclock`, starts the simulator under `xvfb-run` — no window on anybody's desktop, no
sandbox to disable — and checks both pages at 390 and 1280 px for console errors, sideways scrolling and a command
answered. Run it before reaching for a script of your own; write one for what it does not
check.

What none of them shows is **the colour that went to the strip**. Both pages take only
*whether* a pixel is lit from the frame — the bytes arrive already dimmed, and a word at low
brightness would be a dark grey on a dark ground — and the wx window renders brightness as a
grey level and drops the hue. The panel does paint its plate in a hue, but that hue is the
*setting* it read back from command 2 and not the frame, so it says what the clock was told
rather than what it sent. A colour is therefore still checked by reading the bytes in a test.

Two screenshot artefacts worth knowing: `full_page=True` renders a `position: sticky`
element at its scrolled position, so the clock panel appears halfway down the image on a
desktop width — it is not misplaced. And an enormous full-page image is downscaled to
illegibility on the way into a reply; shoot the viewport, or a single element with
`locator.screenshot()`, when something has to be read.

### Screenshotting the simulator

A layout change can be checked directly instead of asking someone to look. The tools
(`imagemagick`, `xdotool`, `x11-utils`) are in the dev container. Four things have to
line up, and each one leaves an empty window list or an empty call behind when it does
not — none of them says what went wrong:

1. **Disable the tool sandbox** for the call. Inside the sandbox a GUI process started
   from the shell is invisible to `xdotool`/`import`, which still connect to the real X
   server and report only the compositor's own windows — so it looks like the app never
   opened a window. A pure X11 client such as `display` behaves the same way, which is
   the quickest way to confirm the sandbox is what is in the way.
2. **`GDK_BACKEND=x11`.** The WSLg variants set `WAYLAND_DISPLAY`, so GTK renders to
   Wayland by default and no X11 tool can see the window.
3. **Start the app inside the same call**, as `(cmd &)`. A separate background call, or
   `setsid`/`nohup`/`disown`, gets killed with exit 144.
4. **Kill it with `pkill -x Wordclock`, never `pkill -f 'bin/Wordclock'`.** `-f` matches
   whole command lines, and the calling shell's own command line contains the pattern —
   so the shell kills itself, the call ends at exit 144, and everything after the `pkill`
   silently never runs. That also looks like the app never opened a window when the
   `pkill` sits at the start of the call.

```bash
(GDK_BACKEND=x11 ./build/host/bin/Wordclock > run.log 2>&1 &) && sleep 6
WIN=$(xdotool search --name "Wordclock Pixels" | head -1)
# Guard the empty case: `import -window ""` waits for the user to click a window and
# takes the call into its timeout instead of failing.
if [ -n "$WIN" ]; then
    import -window "$WIN" shot.png
    xdotool getwindowgeometry "$WIN"  # window size, useful for layout checks
else
    cat run.log                       # an X error here means the app died, not that it is hidden
fi
pkill -x Wordclock
```

Then read `shot.png`. Two limits: the window pops up on the user's real desktop, so keep
the runs short and kill the process afterwards; and **nothing in the window can be driven
synthetically** — Weston's X11 window manager sets no `_NET_ACTIVE_WINDOW`, so
`windowactivate`, key mnemonics and `xdotool click` all do nothing. Not only menus:
clicking a plain `wxButton` at its computed screen position does not open the dialog it
owns either, which is worth knowing before spending a run finding out. Anything that is
not on screen the moment the window opens has to be checked by hand.

An X error in `run.log` — `BadAccess ... MIT-SHM` in particular — is worth a plain retry
before it is taken as evidence against the change under test. It also comes out of a
wedged X connection, for instance after an earlier `import` was left waiting for a click,
and then disappears on the next run. Build the previous commit into a second directory and
run that to tell the two apart.
