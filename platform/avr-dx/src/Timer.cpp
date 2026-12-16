// Copyright 2026 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief 16-bit Timer/Counter type A as periodic interrupt and PWM source.
 *
 * The member functions are instantiated here, once per timer enabled in Timer.h, next to the
 * overflow ISR of that timer.
 */

#include "Timer.h"

#include <avr/interrupt.h>
#include <util/atomic.h>

#include "TimerError.h"
#include "utl/bit.h"

namespace {
// A type A timer counts 16 bit in the single-slope and dual-slope modes this driver uses.
constexpr uint8_t kNumberOfBits{16u};
constexpr uint32_t kResolution{utl::Bit<uint32_t>::ToMask(kNumberOfBits)};
constexpr uint32_t kMaxPrescaler{1024u};
// The longest period a 16-bit TOP reaches at the largest prescaler, counted up and down again.
constexpr uint32_t kMaxPeriod{(kResolution / (F_CPU / 1000000uL)) * kMaxPrescaler * 2u};
}  // namespace

template <typename TimerTraits>
utl::Status Timer<TimerTraits>::Init(uint32_t microseconds,
                                     TimerIsrCallbackFVoid timer_overflow_callback) {
  utl::Status return_value{TimerError::kAlreadyInitialised};

  if (StateType::kNone == state_) {
    state_ = StateType::kInit;

    /*
     * The Dx hands this timer over at its reset values rather than running, the way the
     * xmegaForArduino core used to - but RESET is kept anyway, so that Init() does not depend
     * on what was written to the timer before it. The command is only obeyed while the timer
     * is disabled, hence the order.
     */
    SetRunning(false);
    GetTimer().CTRLESET = TCA_SINGLE_CMD_RESET_gc;

    // Away from the PORTA the route comes up on, before any channel can drive a pin: PA0 and
    // PA2 belong to the strip. See the traits in Timer.h.
    utl::Bit<uint8_t>::WriteBitGroup(PORTMUX.TCAROUTEA, TimerTraits::kRouteMask,
                                     TimerTraits::kRouteGroup);

    /* dual-slope PWM, overflow interrupt at BOTTOM */
    utl::Bit<uint8_t>::WriteBitGroup(GetTimer().CTRLB, TCA_SINGLE_WGMODE_gm,
                                     TCA_SINGLE_WGMODE_DSBOTTOM_gc);

    return_value = SetPeriod(microseconds);
    // Checked for null here, so the attach cannot fail.
    if (timer_overflow_callback != nullptr) {
      AttachInterrupt(timer_overflow_callback);
    }

    state_ = StateType::kReady;
  }
  return return_value;
}

/*
 * The smallest prescaler that brings the period, in undivided timer cycles, inside the counter.
 * Smallest, because every step up halves the resolution of TOP and of the compare values derived
 * from it. Each test shifts the undivided count, so no step depends on what the one before it did
 * to it.
 */
template <typename TimerTraits>
typename Timer<TimerTraits>::TimerClockSelectType Timer<TimerTraits>::ToClockSelect(
    uint32_t timer_cycles) {
  if (timer_cycles < kResolution) {
    return TimerClockSelectType::kNoPrescaler;
  }
  if (utl::Bit<uint32_t>::ShiftDown(
          timer_cycles, ToPrescalerShift(TimerClockSelectType::kPrescale2)) < kResolution) {
    return TimerClockSelectType::kPrescale2;
  }
  if (utl::Bit<uint32_t>::ShiftDown(
          timer_cycles, ToPrescalerShift(TimerClockSelectType::kPrescale4)) < kResolution) {
    return TimerClockSelectType::kPrescale4;
  }
  if (utl::Bit<uint32_t>::ShiftDown(
          timer_cycles, ToPrescalerShift(TimerClockSelectType::kPrescale8)) < kResolution) {
    return TimerClockSelectType::kPrescale8;
  }
  if (utl::Bit<uint32_t>::ShiftDown(
          timer_cycles, ToPrescalerShift(TimerClockSelectType::kPrescale16)) < kResolution) {
    return TimerClockSelectType::kPrescale16;
  }
  if (utl::Bit<uint32_t>::ShiftDown(
          timer_cycles, ToPrescalerShift(TimerClockSelectType::kPrescale64)) < kResolution) {
    return TimerClockSelectType::kPrescale64;
  }
  if (utl::Bit<uint32_t>::ShiftDown(
          timer_cycles, ToPrescalerShift(TimerClockSelectType::kPrescale256)) < kResolution) {
    return TimerClockSelectType::kPrescale256;
  }
  /* kMaxPeriod in SetPeriod() is what keeps this one inside 16 bit */
  return TimerClockSelectType::kPrescale1024;
}

template <typename TimerTraits>
utl::Status Timer<TimerTraits>::SetPeriod(uint32_t microseconds) {
  utl::Status return_value{TimerError::kInvalidPeriod};

  /* Was request out of bounds? An out of range period is refused and changes nothing */
  if ((microseconds > 0u) && (microseconds < kMaxPeriod)) {
    return_value = utl::Status::Ok();
    /*
     * Calculate timer cycles to reach timer period, counter runs backwards after TOP, interrupt is
     * at BOTTOM so divide microseconds by 2
     */
    uint32_t timer_cycles{(kCyclesPerMicrosecond / 2u) * microseconds};
    clock_select_bit_group_ = ToClockSelect(timer_cycles);
    timer_cycles =
        utl::Bit<uint32_t>::ShiftDown(timer_cycles, ToPrescalerShift(clock_select_bit_group_));

    /*
     * A 16-bit access goes through the timer's shared TEMP register, so an ISR touching another
     * 16-bit register of this timer must not get in between.
     * Through the buffer rather than PER: a TOP that lands below the counter mid-period is not
     * picked up until the counter has gone all the way round 0xFFFF, which is one period of
     * several hundred milliseconds in the wrong place. PERBUF is taken over at BOTTOM, where
     * the counter is below any legal TOP - and that holds for a stopped timer as much as for a
     * running one, since Resume() continues mid-period. A timer not yet started has its
     * registers loaded by Start().
     * The compare values go along, recomputed from their duty, so the PWM keeps its ratio
     * across the change and takes the new period at the same BOTTOM.
     */
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
      top_ = static_cast<uint16_t>(timer_cycles);
      GetTimer().PERBUF = top_;
      for (uint_fast8_t channel{0u}; channel < TimerTraits::kNumberOfChannels; channel++) {
        SetCompareBuffer(static_cast<TimerChannelType>(channel));
      }
    }

    if (StateType::kRunning == state_) {
      SetClockSelect(clock_select_bit_group_);
    }
  }
  return return_value;
}

template <typename TimerTraits>
utl::Status Timer<TimerTraits>::Start() {
  utl::Status return_value{TimerError::kNotInitialised};

  if ((StateType::kReady == state_) || (StateType::kRunning == state_) ||
      (StateType::kStopped == state_)) {
    return_value = utl::Status::Ok();
    SetRunning(false);
    LoadPeriodAndCompare();
    SetClockSelect(clock_select_bit_group_);
    /* RESTART clears the counter and the direction, so the first period is a whole one */
    GetTimer().CTRLESET = TCA_SINGLE_CMD_RESTART_gc;
    SetRunning(true);
    state_ = StateType::kRunning;
  }
  return return_value;
}

template <typename TimerTraits>
void Timer<TimerTraits>::Stop() {
  /* Before Init() the timer is not this class's to stop */
  if (StateType::kNone != state_) {
    SetRunning(false);
    if (StateType::kRunning == state_) {
      state_ = StateType::kStopped;
    }
  }
}

template <typename TimerTraits>
utl::Status Timer<TimerTraits>::Resume() {
  utl::Status return_value{TimerError::kNotStopped};

  if (StateType::kStopped == state_) {
    return_value = utl::Status::Ok();
    SetRunning(true);
    state_ = StateType::kRunning;
  }
  return return_value;
}

template <typename TimerTraits>
utl::Status Timer<TimerTraits>::AttachInterrupt(TimerIsrCallbackFVoid timer_overflow_callback) {
  utl::Status return_value{TimerError::kNoCallback};

  if (timer_overflow_callback != nullptr) {
    return_value = utl::Status::Ok();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { timer_overflow_callback_ = timer_overflow_callback; }
    /*
     * The flag is set at every BOTTOM whether the interrupt is on or not, so one left over from
     * while it was off would call the new callback at once. Only then: with the interrupt
     * already on, a set flag is a real overflow about to be served.
     */
    if (utl::Bit<uint8_t>::ReadBitGroup(GetTimer().INTCTRL, TCA_SINGLE_OVF_bm) == 0u) {
      GetTimer().INTFLAGS = TCA_SINGLE_OVF_bm;
    }
    utl::Bit<uint8_t>::SetBits(GetTimer().INTCTRL, TCA_SINGLE_OVF_bm);
  }
  return return_value;
}

template <typename TimerTraits>
void Timer<TimerTraits>::DetachInterrupt() {
  utl::Bit<uint8_t>::ClearBits(GetTimer().INTCTRL, TCA_SINGLE_OVF_bm);
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { timer_overflow_callback_ = nullptr; }
}

template <typename TimerTraits>
utl::Result<uint32_t> Timer<TimerTraits>::Read() {
  utl::Result<uint32_t> return_value{TimerError::kNotRunning};

  if ((StateType::kRunning == state_) || (StateType::kStopped == state_)) {
    uint32_t counter_value{0u};
    uint32_t top_value{0u};
    TimerCountDirection direction{TimerCountDirection::kUp};

    // Counter and direction have to come from the same instant, or a turn at TOP in between
    // reads as a whole period too much
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
      counter_value = GetTimer().CNT;
      top_value = GetTimer().PER;
      direction = GetCountingDirection();
    }
    /* If counter counting down, add top value to current value */
    if (direction == TimerCountDirection::kDown) {
      counter_value = (top_value - counter_value) + top_value;
    }

    return_value = ToMicroseconds(counter_value, clock_select_bit_group_);
  }
  return return_value;
}

template <typename TimerTraits>
void Timer<TimerTraits>::HandleOverflowInterrupt() {
  GetTimer().INTFLAGS = TCA_SINGLE_OVF_bm;
  if (timer_overflow_callback_ != nullptr) {
    timer_overflow_callback_();
  }
}

/*
 * CTRLESET and CTRLECLR are one register seen twice: a write sets or clears the bits it names, and
 * a read of either gives the state. Reading the SET half keeps this looking like the xmega's
 * CTRLGSET.
 */
template <typename TimerTraits>
typename Timer<TimerTraits>::TimerCountDirection Timer<TimerTraits>::GetCountingDirection() {
  return (utl::Bit<uint8_t>::ReadBitGroup(GetTimer().CTRLESET, TCA_SINGLE_DIR_bm) != 0u)
             ? TimerCountDirection::kDown
             : TimerCountDirection::kUp;
}

template <typename TimerTraits>
void Timer<TimerTraits>::SetClockSelect(TimerClockSelectType clock_select) {
  utl::Bit<uint8_t>::WriteBitGroup(GetTimer().CTRLA, TCA_SINGLE_CLKSEL_gm,
                                   static_cast<uint8_t>(clock_select));
}

// Where the xmega stopped its timer by selecting no clock source, this one keeps the prescaler
// and loses ENABLE: the Dx CLKSEL has no OFF to select.
template <typename TimerTraits>
void Timer<TimerTraits>::SetRunning(bool running) {
  if (running) {
    utl::Bit<uint8_t>::SetBits(GetTimer().CTRLA, TCA_SINGLE_ENABLE_bm);
  } else {
    utl::Bit<uint8_t>::ClearBits(GetTimer().CTRLA, TCA_SINGLE_ENABLE_bm);
  }
}

// Called with interrupts off, as the write goes through the TEMP register.
template <typename TimerTraits>
void Timer<TimerTraits>::SetCompareBuffer(TimerChannelType channel) {
  // CMP0BUF..CMP2BUF are consecutive, which Timer.h asserts; the channel was range checked at
  // compile time. The peripheral's struct names them one by one and offers no array of them.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
  (&GetTimer().CMP0BUF)[utl::to_underlying(channel)] =
      ToCompareValue(top_, pwm_duty_[utl::to_underlying(channel)]);
}

/*
 * Straight into PER and CMPn, past the buffers, which is only safe while the timer is disabled -
 * so it is called only then. Without it the first period after Start() would run on whatever the
 * registers held: the buffers are taken over at BOTTOM, and the first BOTTOM after RESTART is a
 * whole period away - with CMPn at the 0 Init()'s RESET left there.
 * Not a forced UPDATE before the RESTART instead: both are written to CTRLESET, and an UPDATE
 * still pending there ORed with RESTART reads as RESET.
 */
template <typename TimerTraits>
void Timer<TimerTraits>::LoadPeriodAndCompare() {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    GetTimer().PER = top_;
    for (uint_fast8_t channel{0u}; channel < TimerTraits::kNumberOfChannels; channel++) {
      /* CMP0..CMP2 are consecutive like their buffers, which Timer.h asserts as well */
      // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
      (&GetTimer().CMP0)[channel] = ToCompareValue(top_, pwm_duty_[channel]);
    }
  }
}

template <typename TimerTraits>
utl::Status Timer<TimerTraits>::EnablePwmChannel(TimerChannelType channel, uint16_t duty) {
  utl::Status const return_value{SetPwmDutyChannel(channel, duty)};

  if (return_value.IsOk()) {
    TimerTraits::GetPort().DIRSET = ToPinMask(channel);
    utl::Bit<uint8_t>::SetBits(GetTimer().CTRLB, ToChannelEnableMask(channel));
  }
  return return_value;
}

template <typename TimerTraits>
void Timer<TimerTraits>::DisablePwmChannel(TimerChannelType channel) {
  utl::Bit<uint8_t>::ClearBits(GetTimer().CTRLB, ToChannelEnableMask(channel));
  /* The pin stays an output, it now shows its PORT.OUT value instead of the waveform */
}

/*
 * Sets the duty of one compare channel, 0 .. kPwmDutyMax. Written to the buffer register, so the
 * new compare value takes effect at the next BOTTOM and a running PWM never sees half a period of
 * each.
 */
template <typename TimerTraits>
utl::Status Timer<TimerTraits>::SetPwmDutyChannel(TimerChannelType channel, uint16_t duty) {
  utl::Status return_value{TimerError::kInvalidDuty};

  if (duty <= kPwmDutyMax) {
    return_value = utl::Status::Ok();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
      pwm_duty_[utl::to_underlying(channel)] = duty;
      SetCompareBuffer(channel);
    }
  }
  return return_value;
}

// The overflow ISRs are local to this file, so Doxygen leaves them out.
/*! \cond */
#if TIMER_USE_TCA0
template class Timer<TimerA0>;
ISR(TCA0_OVF_vect) { Timer<TimerA0>::GetInstance().HandleOverflowInterrupt(); }
#endif

#if TIMER_USE_TCA1
template class Timer<TimerA1>;
ISR(TCA1_OVF_vect) { Timer<TimerA1>::GetInstance().HandleOverflowInterrupt(); }
#endif
/*! \endcond */
