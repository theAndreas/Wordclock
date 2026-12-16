// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief Simulator stub of the BH1750 ambient light sensor driver.
 *
 * Mirrors the public API of the hardware BH1750 driver (mode, illuminance, calibration) so the
 * shared firmware core builds against the simulator. The I2C access paths are stubbed out; no
 * physical sensor is present in the wxWidgets simulator.
 */

#ifndef WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_SIM_BH1750_H_
#define WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_SIM_BH1750_H_

#include <stdint.h>

#include "WordclockPlatform.h"
#include "utl/bit.h"
#include "utl/byte.h"
#include "utl/status.h"
#include "utl/utility.h"

// The configuration: what a build chooses, which docs/conventions.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
/*! \brief The bus address of the sensor; not used, as the simulator opens no bus. */
#define BH1750_I2C_ADDR 0x76u
/*! \brief The scheduler ticks between two calls of BH1750::Task(). */
#define BH1750_TASK_CYCLE 100u

/*!
 * \brief The upper bound of the calibration an uncalibrated clock starts with, in lux.
 *
 * What an uncalibrated clock spreads its brightness between: a dim room and a bright day at a
 * window. Deliberately not the sensor's range, where every indoor reading would sit at the very
 * bottom and hold the display at its floor.
 *
 * It is also the illuminance the slider of the settings window sets at the top of its travel,
 * where it starts.
 */
#define BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE 1000u
/*!
 * \brief The lower bound of the calibration an uncalibrated clock starts with, in lux; see
 *        BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE.
 */
#define BH1750_CALIBRATION_MIN_DEFAULT_LX_VALUE 1u
// NOLINTEND(cppcoreguidelines-macro-usage)

/*!
 * \brief The ambient-light sensor: the illuminance it last read, and the bounds of the calibration
 *        the display's brightness is spread over.
 *
 * The core owns one, inside Illuminance, and reaches it through Task(), the getters and the
 * calibration. It calls no Init(): the sensor has to be ready from its Task() alone.
 *
 * The simulator has no sensor. Task() takes the illuminance the settings window dialled in,
 * through SetSimulatedIlluminance(), so the brightness automatic can be exercised without one.
 * Nothing sets a measurement mode: Init(), SetMode() and ChangeMeasurementTime() are declared but
 * not defined.
 */
class BH1750 {
 private:
  /*! \brief The command that powers the sensor down. */
  static constexpr uint8_t kCmdPowerDown{0b00000000u};
  /*! \brief The command that powers the sensor on. */
  static constexpr uint8_t kCmdPowerOn{0b00000001u};
  /*! \brief The reset command of the sensor. */
  static constexpr uint8_t kCmdReset{0b00000111u};
  /*! \brief The command of BH1750::ModeType::kContinuousHighResMode. */
  static constexpr uint8_t kCmdContinuousHighResMode{0b00010000u};
  /*! \brief The command of BH1750::ModeType::kContinuousHighResMode2. */
  static constexpr uint8_t kCmdContinuousHighResMode2{0b00010001u};
  /*! \brief The command of BH1750::ModeType::kContinuousLowResMode. */
  static constexpr uint8_t kCmdContinuousLowResMode{0b00010011u};
  /*! \brief The command of BH1750::ModeType::kOneTimeHighResMode. */
  static constexpr uint8_t kCmdOneTimeHighResMode{0b00100000u};
  /*! \brief The command of BH1750::ModeType::kOneTimeHighResMode2. */
  static constexpr uint8_t kCmdOneTimeHighResMode2{0b00100001u};
  /*! \brief The command of BH1750::ModeType::kOneTimeLowResMode. */
  static constexpr uint8_t kCmdOneTimeLowResMode{0b00100011u};
  /*! \brief The command that writes the high bits of the measurement time, ORed into it. */
  static constexpr uint8_t kCmdChangeMeasurementTimeHighBits{0b01000000u};
  /*! \brief The command that writes the low bits of the measurement time, ORed into it. */
  static constexpr uint8_t kCmdChangeMeasurementTimeLowBits{0b01100000u};
  /*! \brief What a raw count of the sensor is divided by to give lux. */
  static constexpr float kIlluminanceRawValueDivider{1.2f};

 public:
  /*! \brief An illuminance in lux. */
  using IlluminanceType = uint16_t;

  /*!
   * \brief The largest illuminance the sensor reads, in lux.
   *
   * The sensor's own range, not what the brightness automatic spreads between - see the two
   * calibration defaults below, which the hardware headers carry with the same reasoning.
   */
  static constexpr IlluminanceType kIlluminanceMaxLxValue{65535u};
  /*!
   * \brief The smallest illuminance the sensor reads, in lux, and the one BH1750::GetIlluminance()
   *        returns before the first BH1750::Task().
   */
  static constexpr IlluminanceType kIlluminanceMinLxValue{1u};
  /*! \brief The smallest value BH1750::ChangeMeasurementTime() takes. */
  static constexpr uint8_t kRegMtMinValue{31u};
  /*! \brief The largest value BH1750::ChangeMeasurementTime() takes. */
  static constexpr uint8_t kRegMtMaxValue{254u};
  /*! \brief The value the measurement time register holds before it is changed. */
  static constexpr uint8_t kRegMtDefaultValue{69u};

  /*! \brief A measurement mode of the sensor; its value is the command that selects it. */
  enum class ModeType : uint8_t {
    kNone = 0u, /*!< No mode: the sensor is not set up. */
    /*! \brief Measures again and again, at low resolution. */
    kContinuousLowResMode = kCmdContinuousLowResMode,
    /*! \brief Measures again and again, at high resolution. */
    kContinuousHighResMode = kCmdContinuousHighResMode,
    /*! \brief Measures again and again, at high resolution in half a lux. */
    kContinuousHighResMode2 = kCmdContinuousHighResMode2,
    /*! \brief Measures once, at low resolution, and powers down. */
    kOneTimeLowResMode = kCmdOneTimeLowResMode,
    /*! \brief Measures once, at high resolution, and powers down. */
    kOneTimeHighResMode = kCmdOneTimeHighResMode,
    /*! \brief Measures once, at high resolution in half a lux, and powers down. */
    kOneTimeHighResMode2 = kCmdOneTimeHighResMode2
  };

  /*! \brief The bounds of the calibration, in lux. */
  struct CalibrationValuesType {
    IlluminanceType max_value; /*!< The upper bound, in lux. */
    IlluminanceType min_value; /*!< The lower bound, in lux. */
  };

 private:
  static constexpr uint8_t kTaskCycle{BH1750_TASK_CYCLE};
  ModeType mode_{ModeType::kNone};
  IlluminanceType illuminance_{kIlluminanceMinLxValue};
  CalibrationValuesType calibration_values_{BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE,
                                            BH1750_CALIBRATION_MIN_DEFAULT_LX_VALUE};

  utl::Status ReadIlluminance();
  void SendModeForOneTimeMode();
  utl::Status SendCommand(uint8_t command);

  utl::Status SendMode() { return SendCommand(utl::to_underlying(mode_)); }
  /*
   * Not static, though nothing in it reads a member: it stands in for the backends the
   * clock really runs on, and there the same call reaches a peripheral through instance
   * state. A stand-in that answered the check would have a different API from the thing it
   * stands in for, which is the one property it exists to keep.
   */
  // NOLINTBEGIN(readability-convert-member-functions-to-static)
  // Divided by 1.2 alone, so the result is smaller than the raw value and fits; the backends
  // divide by as little as 0.54 and clamp for that.
  [[nodiscard]] IlluminanceType ConvertRawToLux(IlluminanceType illuminance_raw) const {
    return static_cast<IlluminanceType>(static_cast<float>(illuminance_raw) /
                                        kIlluminanceRawValueDivider);
  }
  // NOLINTEND(readability-convert-member-functions-to-static)
  static constexpr IlluminanceType CombineRawValueParts(utl::byte high_byte, utl::byte low_byte) {
    return static_cast<IlluminanceType>(utl::Bit<uint16_t>::Combine(
        utl::Bit<uint16_t>::ShiftUp(utl::to_integer<uint16_t>(high_byte), 8u),
        utl::to_integer<uint16_t>(low_byte)));
  }
  static constexpr bool IsMtRegValueInRange(uint8_t mt_reg_value) {
    return ((mt_reg_value <= kRegMtMaxValue) && (mt_reg_value >= kRegMtMinValue));
  }

 public:
  /*!
   * \brief Makes a sensor with no mode, the illuminance kIlluminanceMinLxValue and the default
   *        calibration.
   */
  constexpr BH1750() = default;

  /*! \brief Returns the scheduler ticks between two calls of Task(), BH1750_TASK_CYCLE. */
  static constexpr uint8_t GetTaskCycle() { return kTaskCycle; }

  /*!
   * \brief Returns the measurement mode the sensor is in; kNone while it is not set up.
   *
   * Nothing in the simulator sets a mode, so it is always kNone.
   *
   * \return The measurement mode.
   */
  [[nodiscard]] ModeType GetMode() const { return mode_; }

  /*!
   * \brief Returns the illuminance last read, in lux; kIlluminanceMinLxValue until the first
   *        reading.
   *
   * In the simulator, the reading is the one the last Task() took from the settings window.
   *
   * \return The illuminance, in lux.
   */
  [[nodiscard]] IlluminanceType GetIlluminance() const { return illuminance_; }

  /*! \brief Returns both bounds of the calibration. */
  [[nodiscard]] CalibrationValuesType GetCalibrationValues() const { return calibration_values_; }

  /*! \brief Returns the upper bound of the calibration, in lux. */
  [[nodiscard]] IlluminanceType GetCalibrationValuesMaxValue() const {
    return calibration_values_.max_value;
  }

  /*! \brief Returns the lower bound of the calibration, in lux. */
  [[nodiscard]] IlluminanceType GetCalibrationValuesMinValue() const {
    return calibration_values_.min_value;
  }

  /*!
   * \brief Puts the sensor into the measurement mode `mode`.
   *
   * \param[in] mode The mode; kNone is refused.
   * \return Ok, or IlluminanceError::kInvalidMode if `mode` is kNone, or the bus's code if the
   *         sensor did not take it; the mode is then left as it was.
   * \note The simulator declares this function but does not define it, so a call does not link.
   */
  utl::Status SetMode(ModeType mode);

  /*!
   * \brief Sets the upper bound of the calibration.
   *
   * \param[in] max_value The upper bound, in lux.
   */
  void SetCalibrationValuesMaxValue(IlluminanceType max_value) {
    calibration_values_.max_value = max_value;
  }

  /*!
   * \brief Sets the lower bound of the calibration.
   *
   * \param[in] min_value The lower bound, in lux.
   */
  void SetCalibrationValuesMinValue(IlluminanceType min_value) {
    calibration_values_.min_value = min_value;
  }

  /*!
   * \brief Sets both bounds of the calibration.
   *
   * \param[in] calibration_values The upper and the lower bound, in lux.
   */
  void SetCalibrationValues(CalibrationValuesType calibration_values) {
    calibration_values_ = calibration_values;
  }

  /*!
   * \brief Sets the sensor up: opens the bus, powers the sensor on and puts it into `mode`.
   *
   * \param[in] mode The measurement mode; kNone is refused.
   * \return Ok, or the bus's code if the bus did not open or the sensor did not take a command, or
   *         IlluminanceError::kInvalidMode if `mode` is kNone; the mode is then left as it was.
   * \note The simulator declares this function but does not define it, so a call does not link.
   */
  utl::Status Init(ModeType mode);

  /*!
   * \brief Sets the sensor's measurement time register to `mt_reg_value`.
   *
   * \param[in] mt_reg_value The value, from kRegMtMinValue to kRegMtMaxValue.
   * \return Ok, or IlluminanceError::kInvalidMeasurementTime if `mt_reg_value` is out of that
   *         range, or the bus's code if the sensor did not take a command; the readings are then
   *         converted with the measurement time they were converted with before.
   * \note The simulator declares this function but does not define it, so a call does not link.
   */
  utl::Status ChangeMeasurementTime(uint8_t mt_reg_value);

  /*!
   * \brief Takes the illuminance the sensor reads now as the upper bound of the calibration.
   *
   * It runs Task() once and stores the illuminance then held.
   *
   * Always succeeds, unlike on hardware: what the window dialled in is available from the
   * first call, so there is no not-set-up state for the calibration to refuse.
   *
   * \return Ok.
   */
  utl::Status StartCalibrationMaxValue() {
    Task();
    calibration_values_.max_value = illuminance_;
    return utl::Status::Ok();
  }

  /*!
   * \brief Takes the illuminance the sensor reads now as the lower bound of the calibration.
   *
   * It runs Task() once and stores the illuminance then held.
   *
   * Always succeeds, unlike on hardware: what the window dialled in is available from the
   * first call, so there is no not-set-up state for the calibration to refuse.
   *
   * \return Ok.
   */
  utl::Status StartCalibrationMinValue() {
    Task();
    calibration_values_.min_value = illuminance_;
    return utl::Status::Ok();
  }

  /*!
   * \brief Brings the illuminance up to date.
   *
   * On hardware this reads the sensor. Here it takes what the window dialled in, so the
   * brightness automatic can be exercised without a sensor. The value is static because the
   * firmware keeps its BH1750 inside the Illuminance singleton, which leaves the window no
   * instance to talk to.
   */
  void Task() { illuminance_ = simulated_illuminance; }

  /*!
   * \brief Sets the illuminance the next Task() takes, as the settings window's slider does.
   *
   * Shared by every BH1750, as the value is static.
   *
   * \param[in] value The illuminance, in lux.
   */
  static void SetSimulatedIlluminance(IlluminanceType value) { simulated_illuminance = value; }

  /*!
   * \brief Returns the illuminance the next Task() takes, in lux;
   *        BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE until SetSimulatedIlluminance() is called.
   */
  static IlluminanceType GetSimulatedIlluminance() { return simulated_illuminance; }

 private:
  /*
   * a bright room by default, so switching the automatic on does not darken the
   * display before anything was dialled in - the calibrated maximum rather than the
   * sensor's, which is the top of the slider's range in Settings
   */
  static inline IlluminanceType simulated_illuminance{BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE};
};

#endif  // WORDCLOCK_PLATFORM_SIMULATOR_INCLUDE_SIM_BH1750_H_
