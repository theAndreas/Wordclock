patch

The serial commands are read and answered by Utl's command module, in place of the firmware's
own reader and answer printer.

- **Commands:** the answers are the same, byte for byte, but for one space less behind an
  `Api=` error that another part follows, an answer no command gives today. A text option now
  ends before the spaces in front of the next option, so `7 -THallo -A1` shows `Hallo` rather
  than `Hallo ` with a blank column scrolling behind it; the network's name and pass phrase were
  cut so already.
- **Flash:** 692 bytes more on the AVR, as Utl's reader is a general one; the RAM is the same.
