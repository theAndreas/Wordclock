patch

Utl v0.11.0, whose reader of a number gives its end with an error, so the firmware no longer looks
for the end of a number out of range a second time.

- **Answers:** unchanged. A negative number for an option that takes none is still answered as a
  value out of bounds. The AVR image grows by 32 bytes of flash.
