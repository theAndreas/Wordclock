patch

A command's floating-point argument, where a build switches it on, is read by Utl.

- **Floating point:** no command takes one, and the switch is off on every target, so a clock
  built as it comes is unchanged. Switched on, a float has the strict spelling the whole numbers
  have, no space or plus before it, and one too close to zero is refused rather than read as 0.
  The double type is gone: nothing used it.
