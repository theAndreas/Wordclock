# Testing the code

How Wordclock is tested: which kind of test proves what, how a test is named and
written. The code of a test follows
[coding-style.md](coding-style.md), but for the exceptions `test/.clang-tidy` makes and gives its
reasons for. Like coding-style.md, each rule has an id and says what checks it.

## Four kinds of test

| Kind | Where | Proves | Run by |
|---|---|---|---|
| **On the host** | `test/<Module>/<Class>Test.cpp` and `test/<Module>/<name>_test.cpp`, GoogleTest | What the code of `src/` computes: every function, every branch, every edge | `make tests`, `make clang`, `make cxx20`, `make sanitize`, `make coverage` |
| **What must not compile** | `test/compile_fail/*.cpp` | That a misuse is stopped by the compiler, with the message it names | `make tests`, `make cxx20` |
| **Fuzzed** | `test/fuzz/*_fuzz.cpp`, libFuzzer under ASan and UBSan | That what reads bytes or text, a parser or a protocol, holds for every input, not only for those a test thought of | `make fuzz` |
| **On the target** | the image, built for each target without a warning, and on the board itself | What only the target shows: the width of its `int`, text in its flash, the variants as its compiler builds them | `make examples` |

Where host and target differ, a test on the host passes and the device fails. What differs, and
what catches it:

| Difference | Host | Smallest target | Caught by |
|---|---|---|---|
| Width of `int` | 32 bits | 16 bits | coding-style.md T-1 and T-19 |
| Width of a pointer | 64 bits | 16 bits | coding-style.md T-9 |
| Width of `double` | 64 bits | 32 bits | coding-style.md H-7 |
| Constant data | in RAM | in flash, read by its own functions | the profile |
| Compiler and standard | a recent GCC and clang | the target's, as avr-gcc 14 in C++17 | `make examples`, which alone sees what that compiler reports, as `warn_unused_result` through a cast (coding-style.md FN-10) |

| Id | Rule | Checked by |
|---|---|---|
| TS-1 | Every behaviour is tested on the host; the target checks only what the host cannot show. A check on the board that the host could make is a test on the host instead. | Review |
| TS-2 | A misuse that the compiler stops has a case in `test/compile_fail/`, whose line `// Expected: ...` names what only that stop says: the message of a `static_assert`, or the function that is not `constexpr` where a constant evaluation ends at it, as one a value that does not fit calls. | `add_compile_fail_tests()` |
| TS-3 | A bug is fixed after a test that shows it fails, and the test stays. | Review |
| TS-4 | Every line, every branch and every condition of `src/` is reached by a test on the host: each condition of a decision shown to turn its outcome alone (MC/DC), as GCC measures it from version 14. The tests follow what the documentation promises, not what the code does; a line they miss is first a question whether the promise is complete, then one for a test. A branch no test can reach is a question about the code, not about the test; where the code keeps it, as a way out the hardware may take, it is excluded with `GCOVR_EXCL_LINE: `, or `GCOVR_EXCL_BR_LINE: ` for its branches and conditions alone, and the reason, and an exclusion without one fails. Tests that `CMakeLists.txt` does not build, as a backend's suite of its own, count as well, through `coverage_suites()` of `tools/project.sh`. A project brought in below this states what it reaches in `COVERAGE_MINIMUM` of `tools/project.sh`, lines, branches and conditions, and raises it as it reaches more. | `make coverage`, which fails on anything missed, or below `COVERAGE_MINIMUM` |
| TS-24 | Every test on the host passes under AddressSanitizer and UBSan as well, which find what a test passes by chance: a read beyond an array, an overflow of a signed type. | `make sanitize` |

## Files and names

| Id | Rule | Checked by |
|---|---|---|
| TS-5 | One test file per header, in the folder of `test/` that mirrors the header's in `src/`, named as the class it tests and `Test`: `src/Text/MaxMatrixText.h` is tested in `test/Text/MaxMatrixTextTest.cpp`, as its suite is `MaxMatrixTextTest`. A family of functions in lower case takes `_test`: `clamp.h` in `clamp_test.cpp`. CMake takes every such file below `test/`. | Review |
| TS-6 | A test lies in an anonymous namespace, inside the namespace of the code it tests where that has one, as the skeleton's does. | Review |
| TS-7 | The suite is the entity and `Test`, the test is what it does, as a sentence in the third person: `TEST(ClampTest, LimitsAValueBelow)` reads "Clamp limits a value below". No underscore, which GoogleTest reserves; no "Test", "Works" or "Correct" in the name of a test. | Review |
| TS-8 | A test reaches the code through its API only, as a platform does: no `friend`, no `#define private public`, no header of `internal` unless the test is of `internal`. | Review |

## A test

| Id | Rule | Checked by |
|---|---|---|
| TS-9 | One behaviour per test. A test may check it with several expectations, but a second behaviour is a second test. | Review |
| TS-10 | Arrange, act, assert, in that order, each a paragraph of its own; no comment names them. | Review |
| TS-11 | `EXPECT_*` by default; `ASSERT_*` only where the rest of the test would make no sense, as an index after a size that is wrong. | Review |
| TS-12 | The value under test first, the expected second: `EXPECT_EQ(Clamp(42, 0, 10), 10)`. | Review |
| TS-13 | The expected value is written down, not computed: a test that computes it as the code does repeats the code's mistake. | Review |
| TS-14 | No logic in a test: no `if`, no loop over cases. A table of cases is a parameterized test, `TEST_P` with `INSTANTIATE_TEST_SUITE_P`, each case with a name. | Review |
| TS-15 | The edges are tested, each on its own: the least and the greatest value, one beyond each, empty and full, and an overflow where one can happen, as of the clock (H-2). | Review, `make coverage` |
| TS-16 | A `constexpr` function is also tested where the compiler computes it, with a `static_assert` in a test. | Review |
| TS-17 | A fixture only for what two tests or more set up alike. No state shared between tests: each test can run alone and in any order. | `gtest_discover_tests`, Review |
| TS-18 | Deterministic: no real time, no random number, no `sleep`. Time comes from what stands for the clock, set by the test. | Review |
| TS-25 | Each function of the API has a test with an argument outside its contract as well as one inside, where the contract says what happens then: the error it returns, the value it clamps to, the call it ignores. | Review |
| TS-26 | Calls with an order, as `Begin()` before `Update()`, are tested in the wrong one too: no `Begin()`, `Begin()` twice, `Update()` after `End()`. A state machine has a test for each transition, and one for each event that must change nothing. | Review |
## What stands for the hardware

| Id | Rule | Checked by |
|---|---|---|
| TS-19 | The code of `src/` reaches the hardware through what the test can stand in for, as a function or a class handed to it, not through a register; what reads a register lies outside what the host tests. | Review |

## On the target

A firmware has no SelfCheck: its image is built for each target without a warning by
`make examples`, and what only the board shows is checked on the board.

## Fuzzed

| Id | Rule | Checked by |
|---|---|---|
| TS-28 | Code that reads bytes or text from outside, a parser, a protocol, a stored blob, has a fuzzer: `test/fuzz/<name>_fuzz.cpp` for a family of functions, `<Class>Fuzz.cpp` for a class, defining `LLVMFuzzerTestOneInput()`. | Review |
| TS-29 | A fuzzer states what must hold for every input and calls `std::abort()` where it does not; a crash, a read out of bounds and undefined behaviour are found by ASan and UBSan without a word of its own. | Review, `make fuzz` |
| TS-30 | A fuzzer starts each input from the same state: what one input leaves behind makes a crash that its own file does not replay. | Review |
| TS-31 | An input a fuzzer found to fail becomes a test on the host before it is fixed, and its file goes into `test/fuzz/corpus/<name>/`, so that the fuzzer starts from it. | Review |
