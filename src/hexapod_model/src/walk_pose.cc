/**
 * @file walk_pose.cc
 * @brief From the feet of the walk to the angles of the eighteen servos.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_model/walk_pose.h"

#include <cstddef>
#include <format>
#include <numbers>
#include <stdexcept>
#include <string_view>

namespace hexapod::model {

namespace {

constexpr std::size_t kJointsPerLeg{3};
constexpr double kDegreesPerRadian{180.0 / std::numbers::pi};

/** @brief The leg as the URDF names it, such as `L_front`. */
std::string_view LegName(const std::size_t t_leg) {
  constexpr std::string_view kEnding{"_coxa_jnt"};
  const std::string_view coxa = kModelJoints.at(t_leg * kJointsPerLeg).joint;
  return coxa.substr(0, coxa.size() - kEnding.size());
}

/** @brief The body with every joint at 0 and the feet, on average, on the ground. */
BodyPose Standing(const HexapodModel& t_model) {
  if (!t_model.IsUsable()) {
    throw std::invalid_argument("a leg of the model cannot be solved");
  }
  JointArray rest;
  rest.fill(Eigen::Vector3d::Zero());
  FootArray feet;
  t_model.FeetFromJoints(BodyPose{}, rest, &feet);
  double height = 0.0;
  for (const Eigen::Vector3d& foot : feet) {
    height -= foot.z() / static_cast<double>(kLegCount);
  }
  return BodyPose{{0.0, 0.0, height}, Eigen::Quaterniond::Identity()};
}

}  // namespace

WalkPoseSolver::WalkPoseSolver(const HexapodModel& t_model, const JointConvention& t_convention)
    : model_{t_model}, convention_{t_convention}, body_{Standing(t_model)} {}

WalkPose WalkPoseSolver::Solve(const FootArray& t_feet) const {
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    if (!t_feet.at(leg).allFinite()) {
      return {.radians = std::nullopt, .problem = std::format("the place of the foot {} is no number", LegName(leg))};
    }
  }

  JointArray joints;
  StatusArray status{};
  model_.SolveJoints(body_, t_feet, &joints, &status);

  std::array<double, kJointCount> radians{};
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    if (status.at(leg) == InverseKinematicsStatus::Unreachable) {
      const Eigen::Vector3d& foot = t_feet.at(leg);
      return {.radians = std::nullopt,
              .problem = std::format("the leg {} does not reach x {:.3f}, y {:.3f}, z {:.3f} m", LegName(leg), foot.x(),
                                     foot.y(), foot.z())};
    }
    for (std::size_t segment = 0; segment < kJointsPerLeg; ++segment) {
      const std::size_t joint = (leg * kJointsPerLeg) + segment;
      const double command = convention_.ToCommand(joint, joints.at(leg)(static_cast<Eigen::Index>(segment)));
      // The limits of the URDF are a hair wider than those of a servo.
      const bool within = command >= 0.0 && command <= std::numbers::pi;
      if (!within) {
        return {.radians = std::nullopt,
                .problem = std::format("{} would have to stand at {:.1f} degrees, outside 0 to 180",
                                       kModelJoints.at(joint).motor, command * kDegreesPerRadian)};
      }
      radians.at(joint) = command;
    }
    if (status.at(leg) != InverseKinematicsStatus::Success) {
      return {.radians = std::nullopt, .problem = std::format("a joint of {} passes its limit", LegName(leg))};
    }
  }
  return {.radians = radians, .problem = {}};
}

}  // namespace hexapod::model
