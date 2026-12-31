/**
 * @file tilt_filter.h
 * @brief From the pull of gravity to how the joypad is held.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef TILT_FILTER_H
#define TILT_FILTER_H

#include <optional>

#include "motion_sensor.h"

namespace hexapod::joypad {

/** @brief How the joypad is held, in radians, with the signs of `JoypadState.msg`. */
struct Tilt {
  double roll{0.0};  /**< Positive with the left side up. */
  double pitch{0.0}; /**< Positive with the side away from the person down. */
};

struct TiltSettings {
  double filter_s{0.15}; /**< The time constant, which is also the delay of a steady turn. */
  int roll_sign{1};      /**< -1 turns the roll round, should the axis point the other way than the kernel has it. */
  int pitch_sign{1};
  double still_s{3.0}; /**< With no axis changed for so long the sensor says nothing any more. */
};

/**
 * @brief Works out the tilt of the joypad from its accelerometer. No ROS and no device.
 *
 * The three axes go through a low-pass filter of the first order, which takes the shaking of a hand and the
 * pushes of a move out of them. What is left is gravity, and each angle is how far one axis of the joypad leans
 * out of the horizontal: so there is one for every way to hold it, without a jump, and it is 0 upside down.
 * A turn about the vertical changes nothing, and there is no angle for it.
 *
 * A joypad that is out of range still has its device, and the kernel goes on giving its last values. So samples that
 * stay the same to the last bit for `still_s` count as none, until one is different.
 */
class TiltFilter {
 public:
  /** @throws std::invalid_argument if a sign is not 1 or -1, the time constant is not from 0.01 to 2 s, or still_s not
   * from 0.5 to 30 s */
  explicit TiltFilter(const TiltSettings& t_settings);

  /**
   * @brief Take a sample, or that there is none.
   *
   * Without one the tilt is not known any more, and the next sample begins anew.
   *
   * @param t_seconds since the last call
   */
  void Update(const std::optional<Acceleration>& t_sample, double t_seconds) noexcept;

  [[nodiscard]] const std::optional<Tilt>& tilt() const noexcept { return tilt_; }

 private:
  TiltSettings settings_;
  std::optional<Acceleration> last_; /**< As measured. */
  double same_for_s_{0.0};
  std::optional<Acceleration> gravity_;
  std::optional<Tilt> tilt_;
};

}  // namespace hexapod::joypad

#endif  // TILT_FILTER_H
