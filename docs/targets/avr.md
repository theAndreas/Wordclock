
# Target profile: AVR without Arduino

What holds for Wordclock on the AVR, built by avr-gcc and avr-libc through CMake, beyond the
rules of [coding-style.md](../coding-style.md) that hold for every target. The rules there name
this profile where a target decides; the ids here start with `AVR-`.

## What the target is

| What | On the AVR (ATmega328P as the measure; the image is built for the AVR128DA48, whose RAM and flash its data sheet gives) | Consequence |
|---|---|---|
| `int` | 16 bits | Fixed widths (T-1); an overflow the host does not show |
| RAM, flash | 2 KiB, 32 KiB | No recursion (FN-6), the cost of an entity in its block (M-6) |
| Floating point | No unit; `float` in software | Fixed point first (H-7) |
| `double` | 32 bits, the same as `float` | No `double` (H-7) |
| Standard library | None | A library like it, as the ETL or Utl, or written for reuse (M-3) |
| Exceptions, RTTI | None; avr-g++ has no runtime for them, a program is built with `-fno-exceptions -fno-rtti` | M-2 |
| Heap | `malloc` exists, but fragments 2 KiB | M-1 |
| The table of `virtual` functions | Copied from flash into RAM at start, per class | C-6 |
| Compiler | avr-gcc of Ubuntu's gcc-avr, 14, `gnu++17` | `[[nodiscard]]` as it is (FN-10) |

## Rules

| Id | Rule | Checked by |
|---|---|---|
| AVR-1 | Constant text and tables lie in flash, as `PROGMEM`, and are read with `pgm_read_*`; a text as `PSTR("...")`. Flash and RAM are two address spaces: a pointer into flash read as if into RAM reads wrong data, and only the board shows it. | Review |
| AVR-2 | A critical section is `ATOMIC_BLOCK(ATOMIC_RESTORESTATE)` from `<util/atomic.h>`, which restores the interrupt flag as it was. The AVR reads 8 bits in one access: a shared `uint16_t` or wider is read in one (H-6). | Review |
| AVR-3 | Registers and bits by the names of `<avr/io.h>`: `Bit<uint8_t>::SetBits(TIMSK1, _BV(TOIE1))` (H-4, H-9). | Review |
| AVR-4 | Time from a timer of the program's, handed to the library as its clock (H-2, H-3); a counter of milliseconds in 32 bits overflows after 49 days. | Review, a test across the overflow |
| AVR-5 | An interrupt routine is `ISR(vector)` of `<avr/interrupt.h>`; it does not wait on a USART or a clock (H-5). | Review |
| AVR-6 | `_delay_ms()` and `_delay_us()` of `<util/delay.h>` only for the wait a datasheet asks, with a constant, as F_CPU makes it one (H-1). | Review |
| AVR-7 | `asm` only where the AVR needs it, as for a delay exact to the cycle, with its reason (MISRA 10.4.1). | Review |
| AVR-8 | A function that can fail and hands back a value of more than about 4 bytes, as a glyph or a row of a table, writes the value through a `T&` and returns the error alone (FN-8). avr-gcc returns up to 8 bytes in registers, so a value with its error is built on the stack and copied into them and back again, and a larger one is copied into the caller's place: in Wordclock a glyph of up to 22 bytes, returned with its error, cost 614 bytes of flash over five fonts against the out parameter, and neither a result filled in place nor a union in it won much of that back. A value of a few bytes is returned with its error (E-1). | Review, the size before and after |
