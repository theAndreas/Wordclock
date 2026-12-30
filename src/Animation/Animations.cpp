// Copyright 2021 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief What the animations facade does itself.
 */

#include "Animations.h"

#include "AnimationError.h"
#include "Clock.h"
#include "Display.h"
#include "utl/bit.h"
#include "utl/overload.h"
#include "utl/utility.h"

Animations::StateType Animations::GetState() const {
  if ((GetStateOfCurrentAnimation() == Animation::StateType::kClearTime) ||
      (GetStateOfCurrentAnimation() == Animation::StateType::kSetTime)) {
    return StateType::kPending;
  }

  return StateType::kIdle;
}

void Animations::Task(bool show) {
  if ((GetStateOfCurrentAnimation() == Animation::StateType::kClearTime) ||
      (GetStateOfCurrentAnimation() == Animation::StateType::kSetTime)) {
    TaskOfCurrentAnimation();
    // An animation is running here, and Display::Show() is Ok on every backend.
    if (show) {
      static_cast<void>(ShowOfCurrentAnimation());
    }
  }
}

utl::Status Animations::Show() const {
  if ((GetStateOfCurrentAnimation() == Animation::StateType::kClearTime) ||
      (GetStateOfCurrentAnimation() == Animation::StateType::kSetTime)) {
    return ShowOfCurrentAnimation();
  }

  return AnimationError::kNoneRunning;
}

utl::Status Animations::SetTaskCycle(AnimationIdType animation_id, uint8_t cycle) {
  if (!IsAnimationValid(animation_id)) {
    return AnimationError::kInvalidAnimation;
  }
  task_cycles_[utl::to_underlying(animation_id)] = cycle;
  return utl::Status::Ok();
}

utl::Status Animations::SetAnimation(AnimationIdType animation_id) {
  if (!IsAnimationValid(animation_id)) {
    return AnimationError::kInvalidAnimation;
  }

  animation_id_ = animation_id;
  // The selected animation becomes the current one right away, even in a mode that selects
  // on its own; that mode picks again on the next word change
  SwitchCurrentAnimation(animation_id_);
  return utl::Status::Ok();
}

utl::Status Animations::SetMode(ModeType mode) {
  if (!IsModeValid(mode)) {
    return AnimationError::kInvalidMode;
  }

  mode_ = mode;

  // Back to the selected animation. The selecting modes leave the current animation
  // alone and take over on the next word change.
  if (mode_ == ModeType::kFixed) {
    SwitchCurrentAnimation(animation_id_);
  }
  return utl::Status::Ok();
}

utl::Status Animations::SetFavourite(AnimationIdType animation_id, bool favourite) {
  /* AnimationIdType::kNone is no animation and cannot be a favourite */
  if ((utl::to_underlying(animation_id) < kFirstAnimation) || !IsAnimationValid(animation_id)) {
    return AnimationError::kInvalidAnimation;
  }
  // The last favourite may not be dropped, the selecting modes would be left
  // with nothing to pick
  if (!favourite && IsFavourite(animation_id) && (NumberOfFavourites() <= 1u)) {
    return AnimationError::kLastFavourite;
  }

  favourites_[utl::to_underlying(animation_id)] = favourite;
  return utl::Status::Ok();
}

void Animations::InitCurrentAnimation() {
  animations_.visit(
      utl::Overload([](utl::monostate) {}, [](auto& animation) { animation.Init(); }));
}

utl::Status Animations::SetTime(uint8_t hour, uint8_t minute) {
  /*
   * Only while nothing is running, so a word change during a still running animation starts
   * nothing here; the running animation gets the time and ends on it. A new run starts from
   * a freshly initialised animation in every mode: an animation keeps its counters where its
   * last run left them, and Shift, Wipe, Squeeze and Explode words took half their steps on
   * every run after the first while mode kFixed skipped this.
   */
  if (GetStateOfCurrentAnimation() == Animation::StateType::kIdle) {
    if (mode_ == ModeType::kFixed) {
      InitCurrentAnimation();
    } else {
      SelectAnimationOfMode();
    }
  }

  return animations_.visit(utl::Overload(
      [hour, minute](utl::monostate) { return Clock::GetInstance().SetTime(hour, minute); },
      [hour, minute](auto& animation) { return animation.SetTime(hour, minute); }));
}

Animation::StateType Animations::GetStateOfCurrentAnimation() const {
  return animations_.visit(
      utl::Overload([](utl::monostate) { return Animation::StateType::kIdle; },
                    [](auto const& animation) { return animation.GetState(); }));
}

void Animations::TaskOfCurrentAnimation() {
  animations_.visit(
      utl::Overload([](utl::monostate) {}, [](auto& animation) { animation.Task(); }));
}

utl::Status Animations::ShowOfCurrentAnimation() const {
  return animations_.visit(
      utl::Overload([](utl::monostate) { return Display::GetInstance().Show(); },
                    [](auto const& animation) { return animation.Show(); }));
}

void Animations::SelectAnimationOfMode() {
  switch (mode_) {
    case ModeType::kRandom:
      SwitchCurrentAnimation(CalcRandomAnimation());
      break;
    case ModeType::kSequence:
      SwitchCurrentAnimation(CalcNextAnimation());
      break;
    default:
      break;
  }
}

/*
 * The current animation is initialised before it is left rather than overwritten: Fade has
 * set the display's fade level and Flicker may have switched the display off, and only their
 * own Init() puts that back - an animation left half way through SetAnimation() kept
 * the display dimmed. The new one is made anew in the memory the previous one leaves, and
 * initialised before it is used.
 */
void Animations::SwitchCurrentAnimation(AnimationIdType animation_id) {
  InitCurrentAnimation();
  EmplaceAnimation(animation_id);
  InitCurrentAnimation();
}

/*
 * The one place that names an animation's type by its id, and sets the id with it, so that the
 * two cannot disagree and the order of the alternatives of AnimationsType need not follow the
 * ids. No default: -Wswitch names an id added without its case. Long, as one case per id is:
 * split up, an id would have to be looked for in several places.
 */
// NOLINTNEXTLINE(readability-function-size)
void Animations::EmplaceAnimation(AnimationIdType animation_id) {
  current_animation_id_ = animation_id;
  switch (animation_id) {
    case AnimationIdType::kNone:
      animations_.emplace<utl::monostate>();
      break;
#if ANIMATIONS_SUPPORT_CURSOR
    case AnimationIdType::kCursor:
      animations_.emplace<AnimationCursor>();
      break;
#endif
#if ANIMATIONS_SUPPORT_TELETYPE
    case AnimationIdType::kTeletype:
      animations_.emplace<AnimationTeletype>();
      break;
#endif
#if ANIMATIONS_SUPPORT_DROP
    case AnimationIdType::kDrop:
      animations_.emplace<AnimationDrop>();
      break;
#endif
#if ANIMATIONS_SUPPORT_SHIFT
    case AnimationIdType::kShift:
      animations_.emplace<AnimationShift>();
      break;
#endif
#if ANIMATIONS_SUPPORT_FADE
    case AnimationIdType::kFade:
      animations_.emplace<AnimationFade>();
      break;
#endif
#if ANIMATIONS_SUPPORT_SNAKE
    case AnimationIdType::kSnake:
      animations_.emplace<AnimationSnake>();
      break;
#endif
#if ANIMATIONS_SUPPORT_WIPE
    case AnimationIdType::kWipe:
      animations_.emplace<AnimationWipe>();
      break;
#endif
#if ANIMATIONS_SUPPORT_CUBE
    case AnimationIdType::kCube:
      animations_.emplace<AnimationCube>();
      break;
#endif
#if ANIMATIONS_SUPPORT_FLICKER
    case AnimationIdType::kFlicker:
      animations_.emplace<AnimationFlicker>();
      break;
#endif
#if ANIMATIONS_SUPPORT_SQUEEZE
    case AnimationIdType::kSqueeze:
      animations_.emplace<AnimationSqueeze>();
      break;
#endif
#if ANIMATIONS_SUPPORT_EXPLODE_PIXELS
    case AnimationIdType::kExplodePixels:
      animations_.emplace<AnimationExplodePixels>();
      break;
#endif
#if ANIMATIONS_SUPPORT_EXPLODE_WORDS
    case AnimationIdType::kExplodeWords:
      animations_.emplace<AnimationExplodeWords>();
      break;
#endif
#if ANIMATIONS_SUPPORT_MATRIX
    case AnimationIdType::kMatrix:
      animations_.emplace<AnimationMatrix>();
      break;
#endif
#if ANIMATIONS_SUPPORT_ROLL
    case AnimationIdType::kRoll:
      animations_.emplace<AnimationRoll>();
      break;
#endif
#if ANIMATIONS_SUPPORT_COLLAPSE
    case AnimationIdType::kCollapse:
      animations_.emplace<AnimationCollapse>();
      break;
#endif
#if ANIMATIONS_SUPPORT_MORPH
    case AnimationIdType::kMorph:
      animations_.emplace<AnimationMorph>();
      break;
#endif
#if ANIMATIONS_SUPPORT_CROSSFADE
    case AnimationIdType::kCrossfade:
      animations_.emplace<AnimationCrossfade>();
      break;
#endif
#if ANIMATIONS_SUPPORT_DISSOLVE
    case AnimationIdType::kDissolve:
      animations_.emplace<AnimationDissolve>();
      break;
#endif
#if ANIMATIONS_SUPPORT_RIPPLE
    case AnimationIdType::kRipple:
      animations_.emplace<AnimationRipple>();
      break;
#endif
#if ANIMATIONS_SUPPORT_SPIRAL
    case AnimationIdType::kSpiral:
      animations_.emplace<AnimationSpiral>();
      break;
#endif
#if ANIMATIONS_SUPPORT_REELS
    case AnimationIdType::kReels:
      animations_.emplace<AnimationReels>();
      break;
#endif
#if ANIMATIONS_SUPPORT_READING
    case AnimationIdType::kReading:
      animations_.emplace<AnimationReading>();
      break;
#endif
#if ANIMATIONS_SUPPORT_RADAR
    case AnimationIdType::kRadar:
      animations_.emplace<AnimationRadar>();
      break;
#endif
#if ANIMATIONS_SUPPORT_CURTAIN
    case AnimationIdType::kCurtain:
      animations_.emplace<AnimationCurtain>();
      break;
#endif
#if ANIMATIONS_SUPPORT_BLINDS
    case AnimationIdType::kBlinds:
      animations_.emplace<AnimationBlinds>();
      break;
#endif
#if ANIMATIONS_SUPPORT_SAND
    case AnimationIdType::kSand:
      animations_.emplace<AnimationSand>();
      break;
#endif
#if ANIMATIONS_SUPPORT_LIFE
    case AnimationIdType::kLife:
      animations_.emplace<AnimationLife>();
      break;
#endif
#if ANIMATIONS_SUPPORT_DECODE
    case AnimationIdType::kDecode:
      animations_.emplace<AnimationDecode>();
      break;
#endif
#if ANIMATIONS_SUPPORT_SWARM
    case AnimationIdType::kSwarm:
      animations_.emplace<AnimationSwarm>();
      break;
#endif
    case AnimationIdType::kNumberOfAnimations:
      // Not an animation, which the callers check for; none rather than an id without its type
      current_animation_id_ = AnimationIdType::kNone;
      animations_.emplace<utl::monostate>();
      break;
  }
}

Animations::AnimationIdType Animations::CalcRandomAnimation() {
  /*
   * Advancing state instead of deriving it from the time: the same animation would
   * otherwise always run at the same minute of every day. Both halves of the state
   * go into the hash, otherwise the order of animations would repeat every 256
   * minutes instead of every 65536.
   */
  random_state_++;

  unsigned const state{random_state_};
  unsigned const folded_state{utl::Bit<unsigned>::ToggleBitGroup(
      state, utl::Bit<unsigned>::ShiftDown(state, kStateHalfBits))};
  uint8_t hash{static_cast<uint8_t>(folded_state * kRandomHashFactor)};
  hash = static_cast<uint8_t>(Animation::FoldHash(hash) * kRandomHashFactor);

  // Drawn among the favourites only, so the draw counts them and then walks to the one it landed
  // on.
  uint8_t offset{Animation::ScaleHash(hash, NumberOfFavourites())};

  for (uint_fast8_t animation_id{kFirstAnimation}; animation_id < kNumberOfAnimations;
       animation_id++) {
    if (IsFavourite(static_cast<AnimationIdType>(animation_id))) {
      if (offset == 0u) {
        return static_cast<AnimationIdType>(animation_id);
      }
      offset--;
    }
  }

  /* Unreachable while at least one favourite is set, which SetFavourite() enforces */
  return animation_id_;
}

Animations::AnimationIdType Animations::CalcNextAnimation() const {
  /*
   * The selectable animations as a ring, by their place behind kFirstAnimation; None as the
   * running animation means nothing ran yet, so the walk starts from the last place and its
   * first step lands on the first. The remainder keeps every place inside the ring, which is
   * also what tells the analyser that the cast below stays an animation.
   */
  uint_fast8_t const current{utl::to_underlying(current_animation_id_)};
  uint_fast8_t place{(current == utl::to_underlying(AnimationIdType::kNone))
                         ? static_cast<uint_fast8_t>(kNumberOfSelectableAnimations - 1u)
                         : static_cast<uint_fast8_t>(current - kFirstAnimation)};

  // Walks on until it finds a favourite. It cannot loop forever, because at least
  // one favourite is always set and there are only that many animations to try.
  for (uint_fast8_t tries{0u}; tries < kNumberOfSelectableAnimations; tries++) {
    place = static_cast<uint_fast8_t>((place + 1u) % kNumberOfSelectableAnimations);
    auto const next{static_cast<AnimationIdType>(kFirstAnimation + place)};

    if (IsFavourite(next)) {
      return next;
    }
  }

  return animation_id_;
}

// Bit 0, AnimationIdType::kNone, is never set, so every bit counted is an animation; and there are
// no more than kNumberOfAnimations, which is a uint8_t.
uint8_t Animations::NumberOfFavourites() const { return static_cast<uint8_t>(favourites_.count()); }
