# Wordclock: for a coding agent

A German word clock firmware: its portable code in `src/`, tested on the host, and what each
target needs in `platform/<name>/`; C++17, on the AVR `gnu++17`, with Utl in place of the
standard library. This project builds and checks it on the host by GCC and clang, the
simulator among it, for the AVR128DA48 through CMake and avr-gcc, and for the ESP32-S3 and the
RP2350 through PlatformIO.

## Before writing code, read

- [The project's own notes](#the-projects-own-notes) at the end of this file: where Wordclock
  departs from the rules below, which of its documents to read when, its layout, how it is built
  and how a change is delivered.
- [docs/conventions.md](docs/conventions.md): Wordclock's own conventions beside the rules below.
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
  `make examples`, and [docs/sizes-in-prose.md](docs/sizes-in-prose.md) for a sentence with a
  size in it.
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

### Where Wordclock departs from the rules

The rules every project made from the template follows, each with an id that a `NOLINT` or a
review names, are in [docs/coding-style.md](docs/coding-style.md), with
[docs/testing.md](docs/testing.md) and [docs/misra.md](docs/misra.md) beside it. They come from
the template, and `copier update` keeps them current; `docs/targets/avr.md` is the profile of
the AVR128DA48. Wordclock departs from them here:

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

### Which document to read when

| When | Read |
|---|---|
| Before writing or changing code | [docs/conventions.md](docs/conventions.md): Wordclock's own conventions, small functions, header and source, Utl before your own, names, errors, constants and comments |
| Before writing a sentence with a size in it | [docs/sizes-in-prose.md](docs/sizes-in-prose.md): which sizes a script checks against the build, and how the others are written |
| Before checking a change to the web pages or the simulator's window | [docs/looking-at-the-ui.md](docs/looking-at-the-ui.md): driving the pages with Playwright, screenshotting the window, and what fails silently on the way |
| Before a change to a serial command | [docs/serial-commands.md](docs/serial-commands.md): every command the clock answers |
| Before a pattern across the whole tree | [docs/decisions.md](docs/decisions.md): the patterns that a measured build decided |
| Before picking up an open item | [docs/roadmap.md](docs/roadmap.md): what is open, and what settles each item |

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
  (`linux` for X11, `wslg` for WSL2, `macos`); shared editor settings live in the local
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
