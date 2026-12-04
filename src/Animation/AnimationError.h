// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Why the animations did not take a time, a selection or a setting.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_ANIMATIONERROR_H_
#define WORDCLOCK_SRC_ANIMATION_ANIMATIONERROR_H_

#include <stdint.h>

#include "Arduino.h"
#include "utl/error_group.h"

/*! \brief Why the animations did not take a time, a selection or a setting. */
enum class AnimationError : uint8_t {
  kInvalidAnimation, /*!< The animation is none of Animations::AnimationIdType. */
  kInvalidMode,      /*!< The mode is not one of Animations::ModeType. */
  kLastFavourite,    /*!< The animation is the last favourite, which cannot be taken away. */
  kBusy,             /*!< The animation is running; a new run starts once it is idle. */
  kNoneRunning,      /*!< No animation runs, so there is nothing to show. */
};

/*!
 * \brief The name of the group, `"animation"`, in flash; its address is the group.
 */
// NOLINTNEXTLINE(modernize-avoid-c-arrays): the name of a group is a C array, as Utl's are
extern char const kAnimationErrorGroup[] PROGMEM;

/*!
 * \brief Returns the group of an AnimationError, for argument-dependent lookup.
 *
 * \return The group.
 */
constexpr utl::ErrorGroup GetErrorGroup(AnimationError) {
  return utl::ErrorGroup{kAnimationErrorGroup};
}

#endif  // WORDCLOCK_SRC_ANIMATION_ANIMATIONERROR_H_
