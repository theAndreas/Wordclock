// Copyright 2021 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief The animations facade: selects the animation and runs it to change the displayed time.
 */

#ifndef WORDCLOCK_SRC_ANIMATION_ANIMATIONS_H_
#define WORDCLOCK_SRC_ANIMATION_ANIMATIONS_H_

#include <stdint.h>

#include "Animation.h"
#include "AnimationBlinds.h"
#include "AnimationCollapse.h"
#include "AnimationCrossfade.h"
#include "AnimationCube.h"
#include "AnimationCursor.h"
#include "AnimationCurtain.h"
#include "AnimationDecode.h"
#include "AnimationDissolve.h"
#include "AnimationDrop.h"
#include "AnimationExplodePixels.h"
#include "AnimationExplodeWords.h"
#include "AnimationFade.h"
#include "AnimationFlicker.h"
#include "AnimationLife.h"
#include "AnimationMatrix.h"
#include "AnimationMorph.h"
#include "AnimationRadar.h"
#include "AnimationReading.h"
#include "AnimationReels.h"
#include "AnimationRipple.h"
#include "AnimationRoll.h"
#include "AnimationSand.h"
#include "AnimationShift.h"
#include "AnimationSnake.h"
#include "AnimationSpiral.h"
#include "AnimationSqueeze.h"
#include "AnimationSwarm.h"
#include "AnimationTeletype.h"
#include "AnimationWipe.h"
#include "utl/array.h"
#include "utl/bitset.h"
#include "utl/status.h"
#include "utl/utility.h"
#include "utl/variant.h"

// The configuration: what a build chooses, which docs/conventions.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
#define ANIMATIONS_SUPPORT_TELETYPE 1       /*!< Whether Teletype is built in. */
#define ANIMATIONS_SUPPORT_CURSOR 1         /*!< Whether Cursor is built in. */
#define ANIMATIONS_SUPPORT_DROP 1           /*!< Whether Drop is built in. */
#define ANIMATIONS_SUPPORT_WIPE 1           /*!< Whether Wipe is built in. */
#define ANIMATIONS_SUPPORT_SNAKE 1          /*!< Whether Snake is built in. */
#define ANIMATIONS_SUPPORT_SHIFT 1          /*!< Whether Shift is built in. */
#define ANIMATIONS_SUPPORT_FADE 1           /*!< Whether Fade is built in. */
#define ANIMATIONS_SUPPORT_CUBE 1           /*!< Whether Cube is built in. */
#define ANIMATIONS_SUPPORT_FLICKER 1        /*!< Whether Flicker is built in. */
#define ANIMATIONS_SUPPORT_SQUEEZE 1        /*!< Whether Squeeze is built in. */
#define ANIMATIONS_SUPPORT_EXPLODE_PIXELS 1 /*!< Whether Explode pixels is built in. */
#define ANIMATIONS_SUPPORT_EXPLODE_WORDS 1  /*!< Whether Explode words is built in. */
#define ANIMATIONS_SUPPORT_MATRIX 1         /*!< Whether Matrix is built in. */
#define ANIMATIONS_SUPPORT_ROLL 1           /*!< Whether Roll is built in. */
#define ANIMATIONS_SUPPORT_COLLAPSE 1       /*!< Whether Collapse is built in. */
#define ANIMATIONS_SUPPORT_MORPH 1          /*!< Whether Morph is built in. */
#define ANIMATIONS_SUPPORT_CROSSFADE 1      /*!< Whether Crossfade is built in. */
#define ANIMATIONS_SUPPORT_DISSOLVE 1       /*!< Whether Dissolve is built in. */
#define ANIMATIONS_SUPPORT_RIPPLE 1         /*!< Whether Ripple is built in. */
#define ANIMATIONS_SUPPORT_SPIRAL 1         /*!< Whether Spiral is built in. */
#define ANIMATIONS_SUPPORT_REELS 1          /*!< Whether Reels is built in. */
#define ANIMATIONS_SUPPORT_READING 1        /*!< Whether Reading is built in. */
#define ANIMATIONS_SUPPORT_RADAR 1          /*!< Whether Radar is built in. */
#define ANIMATIONS_SUPPORT_CURTAIN 1        /*!< Whether Curtain is built in. */
#define ANIMATIONS_SUPPORT_BLINDS 1         /*!< Whether Blinds is built in. */
#define ANIMATIONS_SUPPORT_SAND 1           /*!< Whether Sand is built in. */
#define ANIMATIONS_SUPPORT_LIFE 1           /*!< Whether Life is built in. */
#define ANIMATIONS_SUPPORT_DECODE 1         /*!< Whether Decode is built in. */
#define ANIMATIONS_SUPPORT_SWARM 1          /*!< Whether Swarm is built in. */

/*!
 * \brief The task cycle every animation starts with, in scheduler ticks: the speed 246 of the
 *        animation command.
 */
#define ANIMATIONS_TASK_CYCLE_INIT_VALUE 10u
// NOLINTEND(cppcoreguidelines-macro-usage)

/*!
 * \brief The animations facade: holds every animation, selects the one that carries a word change,
 *        and runs it.
 *
 * SetTime() starts the current animation on a new time, Task() steps it, and GetState() says
 * whether it still runs. Which animation is current is up to the mode: ModeType::kFixed runs the
 * selected animation, SetAnimation(); ModeType::kRandom and ModeType::kSequence pick one of the
 * favourites, SetFavourite(), on each word change.
 *
 * Every animation keeps its own speed, as a task cycle: the scheduler ticks between two of its
 * steps. The animations share one memory, AnimationsType, so making another one current
 * makes it there anew and initialises it.
 */
class Animations {
 public:
  /*! \brief Whether an animation runs, as GetState() returns it. */
  enum class StateType : uint8_t {
    kNone,   /*!< Not used: GetState() never returns it. */
    kIdle,   /*!< No animation runs. */
    kPending /*!< An animation runs. */
  };

  /*!
   * \brief The animations, by the id the animation command takes.
   *
   * An animation whose `ANIMATIONS_SUPPORT_*` switch is 0 has no value here, and the ids
   * behind it move down by one.
   */
  enum class AnimationIdType : uint8_t {
    kNone, /*!< No animation: the time is drawn without a transition. */
#if ANIMATIONS_SUPPORT_CURSOR
    kCursor, /*!< Cursor, AnimationCursor. */
#endif
#if ANIMATIONS_SUPPORT_TELETYPE
    kTeletype, /*!< Teletype, AnimationTeletype. */
#endif
#if ANIMATIONS_SUPPORT_DROP
    kDrop, /*!< Drop, AnimationDrop. */
#endif
#if ANIMATIONS_SUPPORT_SHIFT
    kShift, /*!< Shift, AnimationShift. */
#endif
#if ANIMATIONS_SUPPORT_FADE
    kFade, /*!< Fade, AnimationFade. */
#endif
#if ANIMATIONS_SUPPORT_SNAKE
    kSnake, /*!< Snake, AnimationSnake. */
#endif
#if ANIMATIONS_SUPPORT_WIPE
    kWipe, /*!< Wipe, AnimationWipe. */
#endif
#if ANIMATIONS_SUPPORT_CUBE
    kCube, /*!< Cube, AnimationCube. */
#endif
#if ANIMATIONS_SUPPORT_FLICKER
    kFlicker, /*!< Flicker, AnimationFlicker. */
#endif
#if ANIMATIONS_SUPPORT_SQUEEZE
    kSqueeze, /*!< Squeeze, AnimationSqueeze. */
#endif
#if ANIMATIONS_SUPPORT_EXPLODE_PIXELS
    kExplodePixels, /*!< Explode pixels, AnimationExplodePixels. */
#endif
#if ANIMATIONS_SUPPORT_EXPLODE_WORDS
    kExplodeWords, /*!< Explode words, AnimationExplodeWords. */
#endif
#if ANIMATIONS_SUPPORT_MATRIX
    kMatrix, /*!< Matrix, AnimationMatrix. */
#endif
#if ANIMATIONS_SUPPORT_ROLL
    kRoll, /*!< Roll, AnimationRoll. */
#endif
#if ANIMATIONS_SUPPORT_COLLAPSE
    kCollapse, /*!< Collapse, AnimationCollapse. */
#endif
#if ANIMATIONS_SUPPORT_MORPH
    kMorph, /*!< Morph, AnimationMorph. */
#endif
#if ANIMATIONS_SUPPORT_CROSSFADE
    kCrossfade, /*!< Crossfade, AnimationCrossfade. */
#endif
#if ANIMATIONS_SUPPORT_DISSOLVE
    kDissolve, /*!< Dissolve, AnimationDissolve. */
#endif
#if ANIMATIONS_SUPPORT_RIPPLE
    kRipple, /*!< Ripple, AnimationRipple. */
#endif
#if ANIMATIONS_SUPPORT_SPIRAL
    kSpiral, /*!< Spiral, AnimationSpiral. */
#endif
#if ANIMATIONS_SUPPORT_REELS
    kReels, /*!< Reels, AnimationReels. */
#endif
#if ANIMATIONS_SUPPORT_READING
    kReading, /*!< Reading, AnimationReading. */
#endif
#if ANIMATIONS_SUPPORT_RADAR
    kRadar, /*!< Radar, AnimationRadar. */
#endif
#if ANIMATIONS_SUPPORT_CURTAIN
    kCurtain, /*!< Curtain, AnimationCurtain. */
#endif
#if ANIMATIONS_SUPPORT_BLINDS
    kBlinds, /*!< Blinds, AnimationBlinds. */
#endif
#if ANIMATIONS_SUPPORT_SAND
    kSand, /*!< Sand, AnimationSand. */
#endif
#if ANIMATIONS_SUPPORT_LIFE
    kLife, /*!< Life, AnimationLife. */
#endif
#if ANIMATIONS_SUPPORT_DECODE
    kDecode, /*!< Decode, AnimationDecode. */
#endif
#if ANIMATIONS_SUPPORT_SWARM
    kSwarm, /*!< Swarm, AnimationSwarm. */
#endif
    kNumberOfAnimations /*!< The number of ids, kNone included; not an animation. */
  };

  /*! \brief The number of animation ids, AnimationIdType::kNone included. */
  static constexpr uint8_t kNumberOfAnimations{
      static_cast<uint8_t>(AnimationIdType::kNumberOfAnimations)};

  /*!
   * \brief The mode: which animation runs on a word change.
   *
   * Only ModeType::kFixed uses the selected animation, the others pick one themselves, which is
   * why selecting an animation and selecting a strategy are two separate settings. They pick
   * among the favourites only, and only while no animation runs.
   */
  enum class ModeType : uint8_t {
    kFixed,        /*!< The selected animation, SetAnimation(), on every word change. */
    kRandom,       /*!< A favourite drawn anew on each word change. */
    kSequence,     /*!< The favourites in turn, in the order of their ids, one per word change. */
    kNumberOfModes /*!< The number of modes; not a mode. */
  };

  /*! \brief The number of modes. */
  static constexpr uint8_t kNumberOfModes{static_cast<uint8_t>(ModeType::kNumberOfModes)};

 private:
  /*
   * The memory of the animations, one at a time, as only one runs at a time: utl::monostate
   * while AnimationIdType::kNone is current. EmplaceAnimation() alone makes an animation in it,
   * and sets current_animation_id_ with it, so the order of the alternatives here is free and
   * an animation switched off by its ANIMATIONS_SUPPORT_* is simply left out.
   */
  // clang-format off: an alternative per line, each under its switch
  using AnimationsType = utl::variant<utl::monostate
#if ANIMATIONS_SUPPORT_CURSOR
      , AnimationCursor
#endif
#if ANIMATIONS_SUPPORT_TELETYPE
      , AnimationTeletype
#endif
#if ANIMATIONS_SUPPORT_DROP
      , AnimationDrop
#endif
#if ANIMATIONS_SUPPORT_SHIFT
      , AnimationShift
#endif
#if ANIMATIONS_SUPPORT_FADE
      , AnimationFade
#endif
#if ANIMATIONS_SUPPORT_SNAKE
      , AnimationSnake
#endif
#if ANIMATIONS_SUPPORT_WIPE
      , AnimationWipe
#endif
#if ANIMATIONS_SUPPORT_CUBE
      , AnimationCube
#endif
#if ANIMATIONS_SUPPORT_FLICKER
      , AnimationFlicker
#endif
#if ANIMATIONS_SUPPORT_SQUEEZE
      , AnimationSqueeze
#endif
#if ANIMATIONS_SUPPORT_EXPLODE_PIXELS
      , AnimationExplodePixels
#endif
#if ANIMATIONS_SUPPORT_EXPLODE_WORDS
      , AnimationExplodeWords
#endif
#if ANIMATIONS_SUPPORT_MATRIX
      , AnimationMatrix
#endif
#if ANIMATIONS_SUPPORT_ROLL
      , AnimationRoll
#endif
#if ANIMATIONS_SUPPORT_COLLAPSE
      , AnimationCollapse
#endif
#if ANIMATIONS_SUPPORT_MORPH
      , AnimationMorph
#endif
#if ANIMATIONS_SUPPORT_CROSSFADE
      , AnimationCrossfade
#endif
#if ANIMATIONS_SUPPORT_DISSOLVE
      , AnimationDissolve
#endif
#if ANIMATIONS_SUPPORT_RIPPLE
      , AnimationRipple
#endif
#if ANIMATIONS_SUPPORT_SPIRAL
      , AnimationSpiral
#endif
#if ANIMATIONS_SUPPORT_REELS
      , AnimationReels
#endif
#if ANIMATIONS_SUPPORT_READING
      , AnimationReading
#endif
#if ANIMATIONS_SUPPORT_RADAR
      , AnimationRadar
#endif
#if ANIMATIONS_SUPPORT_CURTAIN
      , AnimationCurtain
#endif
#if ANIMATIONS_SUPPORT_BLINDS
      , AnimationBlinds
#endif
#if ANIMATIONS_SUPPORT_SAND
      , AnimationSand
#endif
#if ANIMATIONS_SUPPORT_LIFE
      , AnimationLife
#endif
#if ANIMATIONS_SUPPORT_DECODE
      , AnimationDecode
#endif
#if ANIMATIONS_SUPPORT_SWARM
      , AnimationSwarm
#endif
      >;
  // clang-format on

  static constexpr uint8_t kTaskCycleInitValue{ANIMATIONS_TASK_CYCLE_INIT_VALUE};

  // AnimationIdType::kNone means no animation at all, so the ids a mode may pick start
  // behind it
  static constexpr uint8_t kFirstAnimation{utl::to_underlying(AnimationIdType::kNone) + 1u};
  static constexpr uint8_t kNumberOfSelectableAnimations{kNumberOfAnimations - kFirstAnimation};
  /* Odd factor of the hash in CalcRandomAnimation(), see there */
  static constexpr uint8_t kRandomHashFactor{181u};
  /* Half the bits of random_state_, whose high byte is folded onto its low one first */
  static constexpr uint8_t kStateHalfBits{8u};

  /* One bit per animation id */
  using FavouritesType = utl::bitset<kNumberOfAnimations>;

  static_assert(
      utl::to_underlying(AnimationIdType::kNone) == 0u,
      "Animations: kAllFavourites leaves bit 0 out, which has to be AnimationIdType::kNone");
  /* Every animation a favourite, as a new clock has them, and bit 0 left out as no animation */
  static constexpr FavouritesType kAllFavourites{~FavouritesType{1u}};

  utl::array<uint8_t, kNumberOfAnimations> task_cycles_{};
  /* What the user selected, used as it is in ModeType::kFixed */
  AnimationIdType animation_id_{AnimationIdType::kNone};
  /* What is really running, equal to animation_id_ unless a mode selected something */
  AnimationIdType current_animation_id_{AnimationIdType::kNone};
  ModeType mode_{ModeType::kFixed};
  /* Animations the selecting modes may pick, all of them until told otherwise */
  FavouritesType favourites_{kAllFavourites};
  uint16_t random_state_{0u};
  AnimationsType animations_;

  Animations() { task_cycles_.fill(kTaskCycleInitValue); }
  ~Animations() = default;

  [[nodiscard]] Animation::StateType GetStateOfCurrentAnimation() const;
  void TaskOfCurrentAnimation();
  [[nodiscard]] utl::Status ShowOfCurrentAnimation() const;
  void InitCurrentAnimation();
  void SwitchCurrentAnimation(AnimationIdType animation_id);
  void EmplaceAnimation(AnimationIdType animation_id);
  void SelectAnimationOfMode();
  AnimationIdType CalcRandomAnimation();
  [[nodiscard]] AnimationIdType CalcNextAnimation() const;
  [[nodiscard]] uint8_t NumberOfFavourites() const;

  /*
   * The round a knob walks, which is not the one CalcNextAnimation() walks: that one
   * skips everything but the favourites, because ModeType::kSequence picks among those.
   * Stepping the selection by hand may reach every animation, favourite or not.
   */
  static constexpr AnimationIdType ToNextAnimation(AnimationIdType animation_id) {
    return ((utl::to_underlying(animation_id) + 1u) >= kNumberOfAnimations)
               ? AnimationIdType::kNone
               : static_cast<AnimationIdType>(utl::to_underlying(animation_id) + 1u);
  }
  static constexpr AnimationIdType ToPreviousAnimation(AnimationIdType animation_id) {
    return (animation_id == AnimationIdType::kNone)
               ? static_cast<AnimationIdType>(kNumberOfAnimations - 1u)
               : static_cast<AnimationIdType>(utl::to_underlying(animation_id) - 1u);
  }

 public:
  /*! \brief Returns the one animations facade. */
  static Animations& GetInstance() {
    // Made on the first call: the constructor fills the speeds, and Utl's array writes no
    // element at compile time, as it keeps to C++11.
    // NOLINTNEXTLINE(bugprone-dynamic-static-initializers)
    static Animations singleton_instance;
    return singleton_instance;
  }

  /*! \brief Not copied: GetInstance() hands out the one there is. */
  Animations(Animations const&) = delete;
  /*! \brief Not assigned, for the same reason. */
  Animations& operator=(Animations const&) = delete;

  /*!
   * \brief Returns whether an animation runs.
   *
   * \return StateType::kPending while the current animation is in either of its phases,
   *         StateType::kIdle otherwise and while there is no current animation.
   */
  [[nodiscard]] StateType GetState() const;

  /*! \brief Returns the selected animation, the one ModeType::kFixed runs. */
  [[nodiscard]] AnimationIdType GetAnimation() const { return animation_id_; }

  /*! \brief Returns the current animation: the selected one, or the one the mode picked. */
  [[nodiscard]] AnimationIdType GetCurrentAnimation() const { return current_animation_id_; }

  /*! \brief Returns the mode. */
  [[nodiscard]] ModeType GetMode() const { return mode_; }

  /*!
   * \brief Returns whether `animation_id` is a favourite, one that ModeType::kRandom and
   *        ModeType::kSequence may pick.
   *
   * \param[in] animation_id The animation.
   * \return True if it is a favourite; false for AnimationIdType::kNone.
   * \pre `animation_id` is valid, IsAnimationValid(); it is not checked.
   */
  [[nodiscard]] bool IsFavourite(AnimationIdType animation_id) const {
    return favourites_[utl::to_underlying(animation_id)];
  }

  /*!
   * \brief Returns the task cycle of `animation_id`: the scheduler ticks between two of its steps.
   *
   * \param[in] animation_id The animation.
   * \return The task cycle in ticks, 0 for an animation that is stopped.
   * \pre `animation_id` is valid, IsAnimationValid(); it is not checked.
   */
  [[nodiscard]] uint8_t GetTaskCycle(AnimationIdType animation_id) const {
    return task_cycles_[utl::to_underlying(animation_id)];
  }

  /*!
   * \brief Returns the task cycle of the current animation, the one the scheduler runs Task() at.
   *
   * The cycle of the running animation, so every animation keeps its own speed while a mode
   * switches between them.
   *
   * \return The task cycle in ticks, 0 for an animation that is stopped.
   */
  [[nodiscard]] uint8_t GetTaskCycle() const {
    return task_cycles_[utl::to_underlying(current_animation_id_)];
  }

  /*!
   * \brief Sets the task cycle of `animation_id`: the scheduler ticks between two of its steps.
   *
   * Scheduler::ConvertSpeedToTaskCycle() turns the speed of the animation command into it. While
   * the current animation has a cycle of 0, the scheduler does not run Task(), so the animation
   * stops where it is.
   *
   * \param[in] animation_id The animation; AnimationIdType::kNone is taken too.
   * \param[in] cycle The task cycle in ticks, 0 to stop the animation.
   * \return Ok, or AnimationError::kInvalidAnimation if `animation_id` is not valid,
   *         IsAnimationValid(); the task cycles are then left as they were.
   */
  utl::Status SetTaskCycle(AnimationIdType animation_id, uint8_t cycle);

  /*!
   * \brief Selects `animation_id`, the animation ModeType::kFixed runs, and makes it the current
   *        animation at once.
   *
   * The animation that was current is initialised first, which ends it where it stands and
   * puts back what it changed on the display, a fade's dimming or a flicker's switching off.
   * Then `animation_id` is initialised; nothing is drawn. In ModeType::kFixed it runs on the
   * next SetTime(). A mode that picks its own picks again on the next SetTime(),
   * ModeType::kSequence going on with the favourite after `animation_id`.
   *
   * \param[in] animation_id The animation, or AnimationIdType::kNone for none.
   * \return Ok, or AnimationError::kInvalidAnimation if `animation_id` is not valid,
   *         IsAnimationValid(); the selection and the current animation are then left as they were.
   */
  utl::Status SetAnimation(AnimationIdType animation_id);

  /*!
   * \brief Sets the mode, which decides which animation runs on a word change.
   *
   * ModeType::kFixed makes the selected animation the current one again as SetAnimation()
   * does, even if the mode was ModeType::kFixed already. The selecting modes leave the current
   * animation alone and pick on the next SetTime().
   *
   * \param[in] mode The mode.
   * \return Ok, or AnimationError::kInvalidMode if `mode` is not valid, IsModeValid(); the mode is
   *         then left as it was.
   */
  utl::Status SetMode(ModeType mode);

  /*!
   * \brief Sets whether `animation_id` is a favourite, one that ModeType::kRandom and
   *        ModeType::kSequence may pick.
   *
   * Every animation is one by default. A running animation is not affected.
   *
   * \param[in] animation_id The animation.
   * \param[in] favourite True to make it a favourite, false to leave it out.
   * \return Ok, or AnimationError::kInvalidAnimation if `animation_id` is AnimationIdType::kNone or
   *         not valid, or AnimationError::kLastFavourite if `favourite` is false and it is the last
   *         favourite; the favourites are then left as they were.
   */
  utl::Status SetFavourite(AnimationIdType animation_id, bool favourite);

  /*!
   * \brief Puts the animations back to how a new clock has them: every speed at its initial cycle,
   *        every animation a favourite again, nothing selected, and ModeType::kFixed.
   *
   * The same settings the constructor leaves behind. Written out here rather than by
   * constructing a second instance, which a singleton cannot do.
   */
  void ResetToDefaults() {
    task_cycles_.fill(kTaskCycleInitValue);
    favourites_ = kAllFavourites;
    // Both are valid by construction, so neither answer can say anything a caller of
    // ResetToDefaults() could act on.
    SetAnimation(AnimationIdType::kNone);
    SetMode(ModeType::kFixed);
  }

  /*!
   * \brief Selects the animation after the selected one, through SetAnimation(); after the last
   *        comes AnimationIdType::kNone.
   *
   * NextAnimation() and PreviousAnimation() step one animation further and one back, wrapping at
   * both ends, for a control that has no list to pick from. AnimationIdType::kNone is part of
   * that round rather than skipped: "no animation" is a setting like any other, and a knob is
   * the only way somebody without a phone gets back to it. The round reaches every animation,
   * favourite or not.
   *
   * They step the selection, so they mean what `9 -A<id>` means and not what
   * `RpcIdType::kAnimationStart` means - the animation runs at the next word change, and in a
   * mode that picks its own the selection is what ModeType::kFixed would return to. Like
   * SetAnimation(), they end a running animation through its own `Init()` first.
   */
  void NextAnimation() { SetAnimation(ToNextAnimation(animation_id_)); }

  /*!
   * \brief Selects the animation before the selected one, through SetAnimation(); before
   *        AnimationIdType::kNone comes the last.
   *
   * It is NextAnimation() the other way round.
   */
  void PreviousAnimation() { SetAnimation(ToPreviousAnimation(animation_id_)); }

  /*!
   * \brief Runs one step of the current animation, while it runs.
   *
   * It does nothing while no animation runs. The scheduler calls it every GetTaskCycle() ticks,
   * with `show` true.
   *
   * \param[in] show True to show the display after the step, the step that ends the animation
   *                 included; false to leave that to the caller.
   */
  void Task(bool show = false);

  /*!
   * \brief Shows the display while an animation runs, through Display::Show().
   *
   * \return What Display::Show() returns, Ok on every backend, or AnimationError::kNoneRunning
   *         while no animation runs; nothing is shown then.
   */
  [[nodiscard]] utl::Status Show() const;

  /*!
   * \brief Returns whether `animation_id` is an id of AnimationIdType, AnimationIdType::kNone
   *        included.
   *
   * \param[in] animation_id The id.
   * \return True if `animation_id` lies below AnimationIdType::kNumberOfAnimations.
   */
  static bool IsAnimationValid(AnimationIdType animation_id) {
    return animation_id < AnimationIdType::kNumberOfAnimations;
  }

  /*!
   * \brief Returns whether `mode` is a mode.
   *
   * \param[in] mode The mode.
   * \return True if `mode` lies below ModeType::kNumberOfModes.
   */
  static bool IsModeValid(ModeType mode) { return mode < ModeType::kNumberOfModes; }

  /*!
   * \brief Starts the current animation on the time `hour`:`minute`.
   *
   * If none runs, the animation is initialised first, so that every run starts as the first
   * did; in ModeType::kRandom and ModeType::kSequence the mode picks it before. While one runs,
   * the mode picks nothing, and the time goes to the running animation, which runs on and ends
   * on the newer time.
   *
   * With AnimationIdType::kNone current, the words of the time are lit through
   * Clock::SetTime(uint8_t, uint8_t), over what is lit already. Nothing is shown either way; Task()
   * shows the steps.
   *
   * \param[in] hour The hour, 0 to 23.
   * \param[in] minute The minute, 0 to 59.
   * \return What the `SetTime()` of the current animation returns, or with none what
   *         Clock::SetTime(uint8_t, uint8_t) returns. The pick of the mode stands either way.
   */
  utl::Status SetTime(uint8_t hour, uint8_t minute);

  /*!
   * \brief Ends a running animation by initialising it.
   *
   * That is what every animation's own `Init()` already means: back to idle, and its progress
   * reset. The selection and the mode stay as they are, so the next word change animates again.
   *
   * Whatever half-finished frame the animation left is still on the display, so the caller has
   * to draw something over it - DisplayManager::AbortAnimation() is the entry point that does
   * both.
   */
  void Abort() { InitCurrentAnimation(); }
};

#endif  // WORDCLOCK_SRC_ANIMATION_ANIMATIONS_H_
