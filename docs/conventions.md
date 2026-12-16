# Wordclock's conventions

How Wordclock's code is written beyond the rules every project made from the template
follows, [coding-style.md](coding-style.md), [testing.md](testing.md) and
[misra.md](misra.md). Where Wordclock departs from one of those rules, AGENTS.md names the
rule by its id and gives the reason.

These are observed throughout the existing code — follow them rather than
reformatting to a different taste. The layout itself is clang-format's: `.clang-format` is
Google's style with `const` right of what it qualifies, at 100 columns.

## Prefer small functions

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

## Header and source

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

## Utl before your own

What Utl offers is used, not written again here. Before a helper, a container, a conversion or a
read of a table in flash is written, look at the list at the top of Utl's README
(`extern/Utl/README.md`): its errors, `to_underlying()`, `to_chars()` and `from_chars()`, `Bit`,
`flash_span` for a table in `PROGMEM`. A version of this project's own needs a reason Utl's cannot
meet, written beside it - a measured cost, as the fonts' out parameter gives one, not a taste.
Code older than the part of Utl it duplicates moves onto it as the roadmap lists.

## Naming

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

## Errors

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

## Constants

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

## Comments

Comments say *why*, not what — the reasoning that is not recoverable from the
code, such as which alternative was rejected and what went wrong with it. Keep a
comment attached to the function whose behaviour it explains.

Two kinds, as in Utl and MaxMatrix: a Doxygen block `/*! ... */` above a declaration
in the header, for whoever calls it, and a comment on the implementation, `//` for one
or two lines and `/* ... */` with a ` * ` on every line from three. Every file starts
with the copyright, an SPDX line and a `\file` block. What a block holds, and how
`make docs` and `-Wdocumentation` check it, is
[documentation.md](documentation.md).
