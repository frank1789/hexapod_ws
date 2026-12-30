/**
 * @file model_pose.cc
 * @brief The pose asked of the servos, in the names and angles of the URDF.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_model/model_pose.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace hexapod::model {

namespace {

/** @brief `kRestRadians` in degrees, as the wire format and the servos count. */
constexpr double kRestDegrees{90.0};
constexpr double kDegreesPerRadian{180.0 / std::numbers::pi};

}  // namespace

ModelPose::ModelPose(const JointConvention& t_convention) : convention_{t_convention} {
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
    angles.at(joint) = convention_.ToModel(joint, t_radians[index]);
    commanded_degrees.at(joint) = t_radians[index] * kDegreesPerRadian;
  }
  angles_ = angles;
  commanded_degrees_ = commanded_degrees;
}

}  // namespace hexapod::model
