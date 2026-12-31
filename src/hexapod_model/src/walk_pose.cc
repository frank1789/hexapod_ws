/**
 * @file walk_pose.cc
 * @brief From the feet of the walk to the angles of the eighteen servos.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_model/walk_pose.h"

#include <cmath>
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

WalkPoseSolver::WalkPoseSolver(const HexapodModel& t_model, const JointConvention& t_convention, const double t_pivot)
    : model_{t_model}, convention_{t_convention}, body_{Standing(t_model)}, pivot_{t_pivot} {
  if (!std::isfinite(t_pivot)) {
    throw std::invalid_argument("the point the body turns about is no number");
  }
}

BodyPose WalkPoseSolver::Moved(const BodyMove& t_move) const {
  // The order of the rig: Maya turns by rotateX, rotateY and rotateZ, each about an axis that stays put.
  const Eigen::Quaterniond turned = Eigen::AngleAxisd{t_move.pitch, Eigen::Vector3d::UnitY()} *
                                    Eigen::AngleAxisd{t_move.yaw, Eigen::Vector3d::UnitZ()} *
                                    Eigen::AngleAxisd{t_move.roll, Eigen::Vector3d::UnitX()};
  const Eigen::Vector3d pivot{0.0, 0.0, pivot_};
  const Eigen::Vector3d moved{t_move.ahead, t_move.left, t_move.up};
  return BodyPose{body_.position() + moved + pivot - (turned * pivot), turned};
}

WalkPose WalkPoseSolver::Solve(const FootArray& t_feet, const BodyMove& t_move) const {
  if (!std::isfinite(t_move.ahead) || !std::isfinite(t_move.left) || !std::isfinite(t_move.up) ||
      !std::isfinite(t_move.roll) || !std::isfinite(t_move.pitch) || !std::isfinite(t_move.yaw)) {
    return {.radians = std::nullopt, .problem = "the place of the body is no number", .leg = std::nullopt};
  }
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    if (!t_feet.at(leg).allFinite()) {
      return {.radians = std::nullopt,
              .problem = std::format("the place of the foot {} is no number", LegName(leg)),
              .leg = leg};
    }
  }

  JointArray joints;
  StatusArray status{};
  model_.SolveJoints(Moved(t_move), t_feet, &joints, &status);

  std::array<double, kJointCount> radians{};
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    if (status.at(leg) == InverseKinematicsStatus::Unreachable) {
      const Eigen::Vector3d& foot = t_feet.at(leg);
      return {.radians = std::nullopt,
              .problem = std::format("the leg {} does not reach x {:.3f}, y {:.3f}, z {:.3f} m", LegName(leg), foot.x(),
                                     foot.y(), foot.z()),
              .leg = leg};
    }
    for (std::size_t segment = 0; segment < kJointsPerLeg; ++segment) {
      const std::size_t joint = (leg * kJointsPerLeg) + segment;
      const double command = convention_.ToCommand(joint, joints.at(leg)(static_cast<Eigen::Index>(segment)));
      // The limits of the URDF are a hair wider than those of a servo.
      const bool within = command >= 0.0 && command <= std::numbers::pi;
      if (!within) {
        return {.radians = std::nullopt,
                .problem = std::format("{} would have to stand at {:.1f} degrees, outside 0 to 180",
                                       kModelJoints.at(joint).motor, command * kDegreesPerRadian),
                .leg = leg};
      }
      radians.at(joint) = command;
    }
    if (status.at(leg) != InverseKinematicsStatus::Success) {
      return {
          .radians = std::nullopt, .problem = std::format("a joint of {} passes its limit", LegName(leg)), .leg = leg};
    }
  }
  return {.radians = radians, .problem = {}, .leg = std::nullopt};
}

}  // namespace hexapod::model
