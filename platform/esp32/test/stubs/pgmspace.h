// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*
 * Stand-in for the core's pgmspace.h, which arduino-esp32 keeps at the top of its include path
 * and has no avr/pgmspace.h: the part the firmware and Utl use, written as the core writes it,
 * so that the host suite compiles them against what the core gives - pgm_read_dword() a
 * double word, pgm_read_ptr() a pointer, memcpy_P() memcpy() itself.
 */
#ifndef WORDCLOCK_PLATFORM_ESP32_TEST_STUBS_PGMSPACE_H_
#define WORDCLOCK_PLATFORM_ESP32_TEST_STUBS_PGMSPACE_H_
/*
 * A system's header, as the core's is to the libraries that include it: its macros are C casts,
 * which -Wold-style-cast would report wherever Utl's headers expand them.
 */
#pragma GCC system_header
/* Under the framework's names, because it stands in for the framework's header. */
// NOLINTBEGIN(readability-identifier-naming, cppcoreguidelines-macro-usage)
#include <stdint.h>
#include <string.h>

#define PROGMEM
#define PGM_P const char*

#define pgm_read_byte(addr) (*(const unsigned char*)(addr))
#define pgm_read_word(addr)                                    \
  ({                                                           \
    typeof(addr) _addr = (addr);                               \
    *(const unsigned short*)(_addr); /* NOLINT(runtime/int) */ \
  })
/* uint32_t where the core reads an unsigned long, which is 32 bits there and 64 on the host. */
#define pgm_read_dword(addr)     \
  ({                             \
    typeof(addr) _addr = (addr); \
    *(const uint32_t*)(_addr);   \
  })
/*
 * const void* where the core gives void*: the core's cast drops the const of a table of
 * pointers to text, which clang reports under -Wcast-qual when make host-clang compiles Utl's
 * sources here, and GCC, which builds the image, does not.
 */
#define pgm_read_ptr(addr)        \
  ({                              \
    typeof(addr) _addr = (addr);  \
    *(const void* const*)(_addr); \
  })

#define memcmp_P memcmp
#define memcpy_P memcpy
#define strlen_P strlen
// NOLINTEND(readability-identifier-naming, cppcoreguidelines-macro-usage)
#endif  // WORDCLOCK_PLATFORM_ESP32_TEST_STUBS_PGMSPACE_H_
