// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the firmware calls itself.
 *
 * Reported by the status command, and there for one question: whether the clock on the wall is
 * running what was last built for it. It is written into the source rather than derived from the
 * repository, because the two platforms are built by different tools and neither of them has the
 * working tree when it runs the compiler.
 *
 * `make changelog` writes it at a release, as tools/project.mk names this header, and release.yml
 * compares it with the tag. Between releases it stays at the last one.
 */

#ifndef WORDCLOCK_SRC_VERSION_VERSION_H_
#define WORDCLOCK_SRC_VERSION_VERSION_H_

// The configuration: what a build chooses, which docs/conventions.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
#ifndef WORDCLOCK_VERSION
/*!
 * \brief The version of the firmware, as a string: major, minor, patch.
 *
 * A build that wants to say more - a branch, a commit - overrides it from the outside rather than
 * editing this line.
 */
#define WORDCLOCK_VERSION "0.1.0"
#endif
// NOLINTEND(cppcoreguidelines-macro-usage)

#endif  // WORDCLOCK_SRC_VERSION_VERSION_H_
