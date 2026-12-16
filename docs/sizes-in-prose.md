# Sizes in prose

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
