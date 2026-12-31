/**
 * @file motion_sensor.h
 * @brief The accelerometer of the joypad, wherever its samples come from.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef MOTION_SENSOR_H
#define MOTION_SENSOR_H

#include <optional>

namespace hexapod::joypad {

/**
 * @brief What an accelerometer measures, in g, in the axes of the joypad.
 *
 * For a joypad held in front of a person x points to the right, y up and z towards the person. A level joypad that
 * nobody moves measures 1 g along y: gravity shows as a push upwards.
 */
struct Acceleration {
  double x{0.0};
  double y{0.0};
  double z{0.0};
};

/** @brief Something to read samples from. The tests have one without a device. */
class MotionSensor {
 public:
  MotionSensor() = default;
  virtual ~MotionSensor() = default;
  MotionSensor(const MotionSensor&) = delete;
  MotionSensor& operator=(const MotionSensor&) = delete;
  MotionSensor(MotionSensor&&) = delete;
  MotionSensor& operator=(MotionSensor&&) = delete;

  /** @brief The acceleration of now; nothing when the sensor is not there. It does not wait. */
  [[nodiscard]] virtual std::optional<Acceleration> Read() = 0;
};

}  // namespace hexapod::joypad

#endif  // MOTION_SENSOR_H
