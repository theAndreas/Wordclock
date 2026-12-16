// Copyright 2017 Andreas Burnickl
// SPDX-License-Identifier: GPL-3.0-or-later

/*!
 * \file
 * \brief BH1750 ambient light sensor driver over I2C.
 *
 * Mirrors the public API of the simulator's stub, so the firmware's Illuminance module holds either
 * one without knowing which. The register handling follows the xmega driver, which was written
 * against the same datasheet.
 *
 * The sensor is set up from the first Task() rather than from an Init() call, because the core
 * keeps its BH1750 private and never calls one. Setting up lazily also retries, which is what a
 * sensor that is not answering yet after power-on needs - and what a sensor that stops answering
 * later needs, see kReadFailuresBeforeReinit.
 */

#ifndef WORDCLOCK_PLATFORM_ARDUINO_INCLUDE_BH1750_H_
#define WORDCLOCK_PLATFORM_ARDUINO_INCLUDE_BH1750_H_

#include <stdint.h>

#include "Arduino.h"
#include "IlluminanceError.h"
#include "utl/bit.h"
#include "utl/byte.h"
#include "utl/status.h"
#include "utl/utility.h"

// The configuration: what a build chooses, which docs/conventions.md keeps as #define.
// NOLINTBEGIN(cppcoreguidelines-macro-usage)
/*!
 * \brief The bus address of the sensor with its ADDR pin low, the one the driver talks to.
 *
 * The datasheet gives the sensor two addresses, selected by the ADDR pin: 0x23 with it low, 0x5C
 * with it high. The driver sends every command and every read to this one, so a sensor with its
 * ADDR pin high stays silent.
 *
 * The simulator's stub carries 0x76, which is neither - harmless there, because the stub never
 * opens a bus. The xmega driver this one follows carried 0x76 as well; the AVR-Dx backend that
 * replaced it uses 0x23, as this one does.
 */
#define BH1750_I2C_ADDR 0x23u

/* The Arduino core's board-specific defaults, so a devkit needs no change here. */
/*!
 * \brief The pin of the bus's data line, the board's `SDA`.
 *
 * \warning DS3231_I2C_PIN_SDA has to name the same pin, and DS3231_I2C_PIN_SCL the same as
 *          BH1750_I2C_PIN_SCL: there is one bus, and whichever driver opens it first sets its pins.
 *          What a pin named differently does depends on the core; see I2cBus::Open().
 */
#define BH1750_I2C_PIN_SDA SDA
/*! \brief The pin of the bus's clock line, the board's `SCL`. */
#define BH1750_I2C_PIN_SCL SCL
/*! \brief The clock of the bus, in Hz. */
#define BH1750_I2C_FREQUENCY_HZ 100000u

/*!
 * \brief The scheduler ticks between two calls of BH1750::Task().
 *
 * In scheduler ticks, so 100 * 10 ms = 1 s between readings. Has to stay well above the 120 ms a
 * high-resolution conversion takes, or Task() reads a measurement that is not finished yet.
 */
#define BH1750_TASK_CYCLE 100u

/*! \brief The measurement mode BH1750::Task() sets the sensor up in. */
#define BH1750_DEFAULT_MODE ModeType::kContinuousHighResMode

/*!
 * \brief The upper bound of the calibration an uncalibrated clock starts with, in lux.
 *
 * What an uncalibrated clock spreads its brightness between, and deliberately not the sensor's
 * range: 65535 lx is direct sunlight, so a living room at 100 lx would sit at the very bottom of it
 * and the automatic would hold the display at its floor everywhere indoors - which reads as a
 * broken sensor rather than as a default. These two are a dim room and a bright day at a window,
 * the span a clock on a wall actually moves in. Both are starting points only; the two calibration
 * procedures replace them with what the room in front of this clock does.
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
 * The sensor is reached over I2C through `Wire`, opened by I2cBus::Open(), on BH1750_I2C_PIN_SDA
 * and BH1750_I2C_PIN_SCL at BH1750_I2C_FREQUENCY_HZ, and it shares the bus with the DS3231. Task()
 * sets the sensor up while it is not, and sets it up again after kReadFailuresBeforeReinit failed
 * readings in a row.
 */
class BH1750 {
 private:
  /*! \brief The number of bytes of a reading. */
  static constexpr uint8_t kIlluminanceRawValueNumberOfBytes{2u};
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
  /* The measurement time is split over two commands, three high bits and five low ones. */
  /*! \brief The mask of the three high bits of a measurement time, written down unshifted. */
  static constexpr uint8_t kMtRegValueHighBitsGm{0b111u};
  /*! \brief The position of the lowest of the three high bits of a measurement time. */
  static constexpr uint8_t kMtRegValueHighBitsGp{5u};
  /*! \brief The mask of the five low bits of a measurement time, written down unshifted. */
  static constexpr uint8_t kMtRegValueLowBitsGm{0b11111u};
  /*! \brief The position of the lowest of the five low bits of a measurement time. */
  static constexpr uint8_t kMtRegValueLowBitsGp{0u};
  /*!
   * \brief What a raw count of the sensor is divided by to give lux.
   *
   * It holds at the default mode and measurement time; the driver scales it by both.
   */
  static constexpr float kIlluminanceRawValueDivider{1.2f};

 public:
  /*! \brief An illuminance in lux. */
  using IlluminanceType = uint16_t;

  /*!
   * \brief The largest illuminance the sensor reads, in lux.
   *
   * The sensor's own top, which a reading is clamped to - not what the brightness automatic spreads
   * between, see the two calibration defaults below.
   */
  static constexpr IlluminanceType kIlluminanceMaxLxValue{65535u};
  /*!
   * \brief The illuminance BH1750::GetIlluminance() returns before the first reading, in lux.
   *
   * It is not the smallest one the sensor reads here: nothing clamps a reading at this end, so a
   * count below the divider converts to 0 lux.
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
  /*
   * Readings in a row that may fail before the driver sets the sensor up again, so five
   * seconds at kTaskCycle. Long enough that one disturbed transfer keeps the last value,
   * which is what ReadIlluminance() is written for, and short enough that a sensor which
   * came back is picked up while the room still looks the same.
   */
  static constexpr uint8_t kReadFailuresBeforeReinit{5u};
  // The count means half a lux in the two mode 2 variants rather than a whole one, so a
  // reading in them has to be divided by twice as much.
  static constexpr float kHighResMode2Divider{2.0f};

  ModeType mode_{ModeType::kNone};
  IlluminanceType illuminance_{kIlluminanceMinLxValue};
  CalibrationValuesType calibration_values_{BH1750_CALIBRATION_MAX_DEFAULT_LX_VALUE,
                                            BH1750_CALIBRATION_MIN_DEFAULT_LX_VALUE};
  uint8_t measurement_time_{kRegMtDefaultValue};
  uint8_t read_failures_{0u};
  bool bus_started_{false};

  utl::Status StartBus();
  utl::Status ReadIlluminance();
  void SendModeForOneTimeMode();
  static utl::Status SendCommand(uint8_t command);

  utl::Status SendMode() { return SendCommand(utl::to_underlying(mode_)); }
  // Both halves of what Task() checks before it reads: a bus that was opened, and a mode
  // the sensor acknowledged. Clearing either one puts the set-up back on the next run.
  [[nodiscard]] bool IsReady() const { return bus_started_ && (mode_ != ModeType::kNone); }

  /*
   * The datasheet's conversion, which is not the constant it looks like: the divider
   * moves with the mode and with the measurement time. A fixed 1.2 is right only at the
   * default of both - which is what the sensor starts in, and why this went unnoticed.
   */
  [[nodiscard]] float ToLuxDivider() const {
    return kIlluminanceRawValueDivider * ToModeDivider() * ToMeasurementTimeFactor();
  }
  [[nodiscard]] float ToModeDivider() const {
    return IsHighResMode2() ? kHighResMode2Divider : 1.0f;
  }
  // A longer integration counts more for the same light, so the register's distance from
  // its reset value scales the reading back out again.
  [[nodiscard]] float ToMeasurementTimeFactor() const {
    return static_cast<float>(measurement_time_) / kRegMtDefaultValue;
  }
  [[nodiscard]] bool IsHighResMode2() const {
    return (mode_ == ModeType::kContinuousHighResMode2) ||
           (mode_ == ModeType::kOneTimeHighResMode2);
  }

  /*
   * Clamped rather than cast straight: the shortest measurement time divides by about
   * 0.54, which takes a full-scale count past what IlluminanceType holds - and a float
   * that does not fit the integer it is cast to is undefined behaviour, not a wrap.
   */
  [[nodiscard]] IlluminanceType ConvertRawToLux(IlluminanceType illuminance_raw) const {
    float const lux{static_cast<float>(illuminance_raw) / ToLuxDivider()};
    if (lux >= static_cast<float>(kIlluminanceMaxLxValue)) {
      return kIlluminanceMaxLxValue;
    }
    return static_cast<IlluminanceType>(lux);
  }
  static constexpr IlluminanceType CombineRawValueParts(utl::byte high_byte, utl::byte low_byte) {
    return static_cast<IlluminanceType>(utl::Bit<uint16_t>::Combine(
        utl::Bit<uint16_t>::ShiftUp(utl::to_integer<uint16_t>(high_byte), 8u),
        utl::to_integer<uint16_t>(low_byte)));
  }
  static constexpr bool IsMtRegValueInRange(uint8_t mt_reg_value) {
    return ((mt_reg_value <= kRegMtMaxValue) && (mt_reg_value >= kRegMtMinValue));
  }
  [[nodiscard]] bool IsOneTimeMode() const {
    return (mode_ == ModeType::kOneTimeHighResMode) || (mode_ == ModeType::kOneTimeHighResMode2) ||
           (mode_ == ModeType::kOneTimeLowResMode);
  }

  /*
   * One dropped reading keeps the last value on purpose - see ReadIlluminance(). A sensor
   * that stops answering altogether is the other case: that value would otherwise stand
   * for good and the automatic would follow a room it can no longer see. Enough failures
   * therefore drop the mode, which is what puts Task() back to setting the sensor up.
   */
  void CountReadFailure() {
    if (++read_failures_ < kReadFailuresBeforeReinit) {
      return;
    }
    read_failures_ = 0u;
    mode_ = ModeType::kNone;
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
   * It falls back to kNone after kReadFailuresBeforeReinit failed readings in a row too, so that
   * the next Task() sets the sensor up again.
   *
   * \return The measurement mode.
   */
  [[nodiscard]] ModeType GetMode() const { return mode_; }

  /*!
   * \brief Returns the illuminance last read, in lux; kIlluminanceMinLxValue until the first
   *        reading.
   *
   * A failed reading keeps the last value.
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
   * \return Ok, or IlluminanceError::kInvalidMode if `mode` is kNone, or I2cError's code if the
   *         sensor did not take it; the mode is then left as it was.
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
   * Task() calls it with BH1750_DEFAULT_MODE. It opens the bus with I2cBus::Open() unless an
   * earlier call has. With kNone the bus is opened and the sensor powered on before the mode is
   * refused.
   *
   * \param[in] mode The measurement mode; kNone is refused.
   * \return Ok, or I2cError's code if the bus did not open or the sensor did not take a command, or
   *         IlluminanceError::kInvalidMode if `mode` is kNone; the mode is then left as it was.
   */
  utl::Status Init(ModeType mode);

  /*!
   * \brief Sets the sensor's measurement time register to `mt_reg_value`.
   *
   * It sends the mode again afterwards, as the sensor takes the new time only with the next
   * measurement command.
   *
   * \param[in] mt_reg_value The value, from kRegMtMinValue to kRegMtMaxValue.
   * \return Ok, or IlluminanceError::kInvalidMeasurementTime if `mt_reg_value` is out of that
   *         range, or I2cError's code if the sensor did not take a command; the readings are then
   *         converted with the measurement time they were converted with before.
   * \note While the sensor is not set up, the mode it sends again is kNone, whose value is the
   *       command that powers the sensor down.
   */
  utl::Status ChangeMeasurementTime(uint8_t mt_reg_value);

  /*!
   * \brief Takes the illuminance the sensor reads now as the upper bound of the calibration.
   *
   * It runs Task() once and stores the illuminance then held.
   *
   * Refused while the sensor is not set up, rather than storing whatever Illuminance happens to
   * hold: a clock calibrated in that state would keep a bound the sensor never measured,
   * Persistence would save it, and a stored zero maximum switches the automatic off for good.
   * The caller reports the refusal, so it is visible instead of silent.
   *
   * \return Ok, or IlluminanceError::kNotReady while the sensor is not set up; the calibration is
   *         then left as it was.
   */
  utl::Status StartCalibrationMaxValue() {
    if (!IsReady()) {
      return IlluminanceError::kNotReady;
    }
    Task();
    calibration_values_.max_value = illuminance_;
    return utl::Status::Ok();
  }

  /*!
   * \brief Takes the illuminance the sensor reads now as the lower bound of the calibration.
   *
   * It runs Task() once and stores the illuminance then held. Refused while the sensor is not
   * set up, for the reason StartCalibrationMaxValue() gives.
   *
   * \return Ok, or IlluminanceError::kNotReady while the sensor is not set up; the calibration is
   *         then left as it was.
   */
  utl::Status StartCalibrationMinValue() {
    if (!IsReady()) {
      return IlluminanceError::kNotReady;
    }
    Task();
    calibration_values_.min_value = illuminance_;
    return utl::Status::Ok();
  }

  /*!
   * \brief Brings the illuminance up to date.
   *
   * While the sensor is not set up, it sets it up with Init() and reads nothing on that run.
   * From then on it reads the sensor. After a reading it starts the next measurement in a
   * one-time mode; after kReadFailuresBeforeReinit failed ones in a row it drops the mode, so
   * that the next run sets the sensor up again.
   *
   * It runs every BH1750_TASK_CYCLE ticks, so once a second. That is what lets a one-time
   * measurement be triggered at the end and collected on the next run: the 120 ms it needs are
   * long gone by then, and nothing here has to wait for the conversion.
   */
  void Task();
};

#endif  // WORDCLOCK_PLATFORM_ARDUINO_INCLUDE_BH1750_H_
