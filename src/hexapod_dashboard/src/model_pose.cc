/**
 * @file model_pose.cc
 * @brief The pose asked of the servos, in the names and angles of the URDF.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_dashboard/model_pose.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace hexapod::dashboard {

namespace {

/** @brief Where `joint_command` puts a joint at rest. */
constexpr double kRestRadians{std::numbers::pi / 2.0};
/** @brief The same in degrees, as the wire format and the servos count. */
constexpr double kRestDegrees{90.0};
constexpr double kDegreesPerRadian{180.0 / std::numbers::pi};

}  // namespace

const std::array<ModelJoint, kJointCount> kModelJoints{{
    {.motor = "L_coxaA", .joint = "L_front_coxa_jnt"},
    {.motor = "L_femurA", .joint = "L_front_femur_jnt"},
    {.motor = "L_tibiaA", .joint = "L_front_tibia_jnt"},
    {.motor = "L_coxaB", .joint = "L_mid_coxa_jnt"},
    {.motor = "L_femurB", .joint = "L_mid_femur_jnt"},
    {.motor = "L_tibiaB", .joint = "L_mid_tibia_jnt"},
    {.motor = "L_coxaC", .joint = "L_back_coxa_jnt"},
    {.motor = "L_femurC", .joint = "L_back_femur_jnt"},
    {.motor = "L_tibiaC", .joint = "L_back_tibia_jnt"},
    {.motor = "R_coxaA", .joint = "R_front_coxa_jnt"},
    {.motor = "R_femurA", .joint = "R_front_femur_jnt"},
    {.motor = "R_tibiaA", .joint = "R_front_tibia_jnt"},
    {.motor = "R_coxaB", .joint = "R_mid_coxa_jnt"},
    {.motor = "R_femurB", .joint = "R_mid_femur_jnt"},
    {.motor = "R_tibiaB", .joint = "R_mid_tibia_jnt"},
    {.motor = "R_coxaC", .joint = "R_back_coxa_jnt"},
    {.motor = "R_femurC", .joint = "R_back_femur_jnt"},
    {.motor = "R_tibiaC", .joint = "R_back_tibia_jnt"},
}};

ModelPose::ModelPose(const std::span<const double> t_signs) {
  if (t_signs.size() != kJointCount) {
    throw std::invalid_argument("the signs need one number for each of the eighteen joints");
  }
  if (!std::ranges::all_of(t_signs, [](const double t_sign) { return t_sign == 1.0 || t_sign == -1.0; })) {
    throw std::invalid_argument("a sign is +1 or -1");
  }
  std::ranges::copy(t_signs, signs_.begin());
  commanded_degrees_.fill(kRestDegrees);
}

void ModelPose::Update(const std::span<const std::string> t_motors, const std::span<const double> t_radians) {
  if (t_motors.size() != t_radians.size()) {
    throw std::invalid_argument("the pose has " + std::to_string(t_motors.size()) + " names and " +
                                std::to_string(t_radians.size()) + " angles");
  }
  auto angles = angles_;
  auto commanded_degrees = commanded_degrees_;
  for (std::size_t index = 0; index < t_motors.size(); ++index) {
    const auto* const found = std::ranges::find(kModelJoints, t_motors[index], &ModelJoint::motor);
    if (found == kModelJoints.end()) {
      throw std::invalid_argument("no motor is called '" + t_motors[index] + "'");
    }
    if (!std::isfinite(t_radians[index])) {
      throw std::invalid_argument("the angle of '" + t_motors[index] + "' is not a number");
    }
    const auto joint = static_cast<std::size_t>(found - kModelJoints.begin());
    angles.at(joint) = signs_.at(joint) * (t_radians[index] - kRestRadians);
    commanded_degrees.at(joint) = t_radians[index] * kDegreesPerRadian;
  }
  angles_ = angles;
  commanded_degrees_ = commanded_degrees;
}

}  // namespace hexapod::dashboard
