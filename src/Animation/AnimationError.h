// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the animations did not take a time, a selection or a setting.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_ANIMATIONERROR_H_
#define WORDCLOCK_SRC_ANIMATION_ANIMATIONERROR_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/error_group.h"

/*! \brief Why the animations did not take a time, a selection or a setting. */
enum class AnimationError : uint8_t {
  kInvalidAnimation, /*!< The animation is none of Animations::AnimationIdType. */
  kInvalidMode,      /*!< The mode is not one of Animations::ModeType. */
  kLastFavourite,    /*!< The animation is the last favourite, which cannot be taken away. */
  kBusy,             /*!< The animation is running; a new run starts once it is idle. */
  kNoneRunning,      /*!< No animation runs, so there is nothing to show. */
  kCount,            /*!< No code: the number of codes, which sizes the table. */
};

/*!
 * \brief The name of the group, `"animation"`, in flash; its address is the group.
 */
// NOLINTBEGIN(bugprone-dynamic-static-initializers): defined constant in the source
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kAnimationErrorGroup[] PROGMEM;

/*! \brief The entries of the codes of an AnimationError, one per code, in flash. */
extern utl::ErrorTable<AnimationError> const kAnimationErrors PROGMEM;
// NOLINTEND(bugprone-dynamic-static-initializers)

/*!
 * \brief Returns the table of an AnimationError, for argument-dependent lookup.
 *
 * \return The table.
 */
constexpr utl::ErrorTable<AnimationError> const& GetErrorTable(AnimationError) {
  return kAnimationErrors;
}

#endif  // WORDCLOCK_SRC_ANIMATION_ANIMATIONERROR_H_
