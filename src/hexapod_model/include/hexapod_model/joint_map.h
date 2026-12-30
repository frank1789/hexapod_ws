/**
 * @file joint_map.h
 * @brief Which servo turns which joint of the URDF, and how their angles compare.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_MODEL_JOINT_MAP_H_
#define HEXAPOD_MODEL_JOINT_MAP_H_

#include <array>
#include <cstddef>
#include <numbers>
#include <span>
#include <string_view>

namespace hexapod::model {

/** @brief Six legs of three joints. */
inline constexpr std::size_t kJointCount{18};

/** @brief Where `joint_command` puts a joint at rest: the middle of 0 to 180 degrees, in radians. */
inline constexpr double kRestRadians{std::numbers::pi / 2.0};

/** @brief One servo and the joint of the URDF it turns. */
struct ModelJoint {
  std::string_view motor; /**< as in `motors.lua`, such as `L_coxaA` */
  std::string_view joint; /**< as in `Hexapod.urdf`, such as `L_front_coxa_jnt` */
};

/**
 * @brief Every servo with its joint: the only table of them in the C++ of this workspace.
 *
 * Leg by leg in the order of `LegIndex`, and for each leg coxa, femur, tibia.
 *
 * A, B and C are the front, middle and back legs: said by the owner of the
 * robot on 20 December 2026 and recorded in `tools/maya/README.md`. Nobody has
 * checked it on the robot.
 */
extern const std::array<ModelJoint, kJointCount> kModelJoints;

/**
 * @brief Turns the angles of `joint_command` into those of the URDF, and back.
 *
 * `joint_command` runs from 0 to π with π/2 at rest; the URDF centres every
 * joint on 0. The direction a servo turns its joint was never measured, so it
 * is a setting, `config/joints.yaml`: +1 or -1 for each joint, in the order of
 * `kModelJoints`. Whoever commands a pose and whoever shows one read that file.
 */
class JointConvention {
 public:
  /**
   * @param t_signs +1 or -1 for each joint, in the order of `kModelJoints`
   * @throws std::invalid_argument unless there are eighteen, each +1 or -1
   */
  explicit JointConvention(std::span<const double> t_signs);

  /** @brief The angle of the URDF for one of `joint_command`, radians. */
  [[nodiscard]] double ToModel(std::size_t t_joint, double t_command) const;

  /** @brief The angle of `joint_command` for one of the URDF, radians. Nothing is clamped. */
  [[nodiscard]] double ToCommand(std::size_t t_joint, double t_model) const;

 private:
  std::array<double, kJointCount> signs_{};
};

}  // namespace hexapod::model

#endif  // HEXAPOD_MODEL_JOINT_MAP_H_
