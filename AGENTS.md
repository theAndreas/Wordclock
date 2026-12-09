# Wordclock: for a coding agent

A German word clock firmware: its portable code in `src/`, tested on the host, and what each
target needs in `platform/<name>/`; C++17, on the AVR `gnu++17`, with Utl in place of the
standard library. This project builds and checks it on the host by GCC and clang, the
simulator among it, for the AVR128DA48 through CMake and avr-gcc, and for the ESP32-S3 and the
RP2350 through PlatformIO.

## Before writing code, read

- [CLAUDE.md](CLAUDE.md): Wordclock's own conventions, where it departs from the rules below,
  its layout, how it is built and how a change is delivered.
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
names a rule by its id and gives the reason to depart from it - Wordclock's are at the top of
CLAUDE.md. Where they and your habits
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
   A pull request's description says what changes for whoever runs the clock, why, and how it
   was checked; not the code: no function names, no walk through the files, no snippets. The
   diff shows those. "Delivering a change" in CLAUDE.md says how long and what goes on a branch.
3. **Only what was asked.** No refactoring, renaming or reformatting of code you were not asked
   to touch.

After every step:

```bash
make lint      # clang-format, cpplint, shellcheck, actionlint, ruff: seconds
make tidy      # clang-tidy, for the host and the board
make tests     # GoogleTest on the host
```

`make fmt` formats the code and the Doxygen blocks in place.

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
  `make examples`, and "Sizes in prose" of CLAUDE.md for a sentence with a size in it.
- Each rule of `tools/stack.toml`, if there is one, still holds: where `make stack` finds that a
  rule cuts other calls than `tools/stack_cuts.txt` lists, read its reason against the changed
  programs, and only where it holds, `make stack FIX=1`; where it does not, change the rule.
- What a user of the firmware notices is in an entry of `changelog.d/`: a file of its own, named
  after the branch with `-` for `/`, not a change to `CHANGELOG.md`, which only a release writes
  (`make changelog`). `tools/changelog.py` says how it is written.
- Your answer names every rule you deviated from, and why.

Before a pull request that adds or changes behaviour, and before further commits of new
behaviour to one that is open, the change is reviewed by a reviewer who has not seen how it came
about: a subagent or a new session, for Claude the agent `code-reviewer` of `.claude/agents/`.
Give it the task and where the change is, not your reasoning, so that its reading is its own.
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

`.clang-tidy`, `.clang-format`, `CPPLINT.cfg`, the `Makefile`, `tools/`, `.github/` and
`.claude/agents/code-reviewer.md` come from the template and are updated by `copier update`.
Change them only when asked; a project's own exception goes at the end of a list, with its
reason.

A note below departs from `docs/` only as a `NOLINT` departs from a check (S-1): it names the
rule by its id and says why the project departs from it, as "F-3: the files keep their names,
as a platform includes them by these". A note that asks for what a rule forbids and names no id
is no exception: the rule holds. Follow the rule, and say in your answer which note goes against
it, so that the note is given its id and reason or is taken out.

## The project's own notes

<!-- What an agent has to know of this project beyond the template: its design, its terms, what
     not to touch. The template wrote this section once; an update keeps what is added here. -->

They are in [CLAUDE.md](CLAUDE.md), which every agent reads first: the departures from `docs/`,
each by its id and reason, at its top; then Wordclock's conventions, its layout, its build, how a
change is delivered, the sizes the documentation states, and how the two web pages and the
simulator are looked at.
