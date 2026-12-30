/**
 * @file model_pose.h
 * @brief The pose asked of the servos, in the names and angles of the URDF.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_MODEL_MODEL_POSE_H_
#define HEXAPOD_MODEL_MODEL_POSE_H_

#include <array>
#include <cstddef>
#include <span>
#include <string>

#include "hexapod_model/joint_map.h"

namespace hexapod::model {

/**
 * @brief Keeps the newest angle of every joint, as the URDF counts it.
 *
 * A model that was sent no pose stands at rest.
 *
 * Beside the angles of the URDF it keeps the same pose as it was commanded, in
 * degrees and before any sign: what a servo was asked for, to be read without
 * arithmetic.
 */
class ModelPose {
 public:
  explicit ModelPose(const JointConvention& t_convention);

  /**
   * @brief Take the angles of a `joint_command`.
   *
   * A message may name some of the motors: the others keep their angle. A
   * message with anything wrong in it changes nothing.
   *
   * @param t_motors names of the motors
   * @param t_radians their angles, π/2 at rest
   * @throws std::invalid_argument on a motor that does not exist, a count
   *         that differs from the names, or an angle that is not a number
   */
  void Update(std::span<const std::string> t_motors, std::span<const double> t_radians);

  /** @brief The angles in radians, 0 at rest, in the order of `kModelJoints`. */
  [[nodiscard]] const std::array<double, kJointCount>& angles() const { return angles_; }

  /**
   * @brief The angles as they were commanded, in degrees, in the order of `kModelJoints`.
   *
   * `joint_command` turned into degrees and nothing else: 90 at rest, 0 to 180
   * for a pose the servos accept. No sign is applied and nothing is clamped, so
   * a pose out of that range reads as it was sent.
   */
  [[nodiscard]] const std::array<double, kJointCount>& commanded_degrees() const { return commanded_degrees_; }

 private:
  JointConvention convention_;
  std::array<double, kJointCount> angles_{};
  std::array<double, kJointCount> commanded_degrees_{};
};

}  // namespace hexapod::model

#endif  // HEXAPOD_MODEL_MODEL_POSE_H_
