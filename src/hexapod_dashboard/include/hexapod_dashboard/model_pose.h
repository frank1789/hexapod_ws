/**
 * @file model_pose.h
 * @brief The pose asked of the servos, in the names and angles of the URDF.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_DASHBOARD_MODEL_POSE_H_
#define HEXAPOD_DASHBOARD_MODEL_POSE_H_

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace hexapod::dashboard {

/** @brief Six legs of three joints. */
inline constexpr std::size_t kJointCount{18};

/** @brief One servo and the joint of the URDF it turns. */
struct ModelJoint {
  std::string_view motor; /**< as in `motors.lua`, such as `L_coxaA` */
  std::string_view joint; /**< as in `Hexapod.urdf`, such as `L_front_coxa_jnt` */
};

/**
 * @brief Every servo with its joint.
 *
 * A, B and C are the front, middle and back legs: said by the owner of the
 * robot on 20 December 2026 and recorded in `tools/maya/README.md`.
 */
extern const std::array<ModelJoint, kJointCount> kModelJoints;

/**
 * @brief Keeps the newest angle of every joint, as the URDF counts it.
 *
 * `joint_command` runs from 0 to π with π/2 at rest; the URDF centres every
 * joint on 0. The direction a servo turns its joint was never measured, so it
 * is a setting: +1 or -1 for each joint, in the order of `kModelJoints`.
 *
 * A model that was sent no pose stands at rest.
 *
 * Beside the angles of the URDF it keeps the same pose as it was commanded, in
 * degrees and before any sign: what a servo was asked for, to be read without
 * arithmetic.
 */
class ModelPose {
 public:
  /**
   * @param t_signs +1 or -1 for each joint, in the order of `kModelJoints`
   * @throws std::invalid_argument unless there are eighteen, each +1 or -1
   */
  explicit ModelPose(std::span<const double> t_signs);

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
  std::array<double, kJointCount> signs_{};
  std::array<double, kJointCount> angles_{};
  std::array<double, kJointCount> commanded_degrees_{};
};

}  // namespace hexapod::dashboard

#endif  // HEXAPOD_DASHBOARD_MODEL_POSE_H_
