/**
 * @file test_walk_loop.cpp
 * @brief The walk, through the angles of the servos, to the robot a viewer shows, and back to the feet.
 *
 * ```
 * GaitEngine -> WalkPoseSolver -> names and radians, as on joint_command
 *            -> ModelPose, what the dashboard makes of them -> the joints of the URDF by name -> the feet
 * ```
 *
 * The way back goes by the URDF, not by legs.lua and the kinematics that made the angles,
 * so that one mistake in them cannot cancel out.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>
#include <urdf/model.h>

#include <Eigen/Geometry>
#include <algorithm>
#include <ament_index_cpp/get_package_share_directory.hpp>
#include <array>
#include <cstddef>
#include <map>
#include <rclcpp/parameter_map.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#include "configuration_loader.h"
#include "hexapod_gait/gait_engine.h"
#include "hexapod_model/model_pose.h"
#include "hexapod_model/walk_pose.h"

namespace {

using hexapod::gait::Drive;
using hexapod::gait::GaitEngine;
using hexapod::gait::kGaits;
using hexapod::gait::kLegCount;
using hexapod::gait::kLegNames;
using hexapod::gait::WalkSettings;
using hexapod::model::ConfigurationPath;
using hexapod::model::FootArray;
using hexapod::model::HexapodModel;
using hexapod::model::JointConvention;
using hexapod::model::kJointCount;
using hexapod::model::kModelJoints;
using hexapod::model::LoadRobotConfiguration;
using hexapod::model::ModelPose;
using hexapod::model::WalkPose;
using hexapod::model::WalkPoseSolver;

/** @brief A tenth of a millimetre: legs.lua was read off the URDF and rounded to a thousandth. */
constexpr double kToleranceM{1e-4};
constexpr double kTickS{0.02};
constexpr int kTicks{300};

using Signs = std::array<double, kJointCount>;

std::string Share(const std::string& t_package) { return ament_index_cpp::get_package_share_directory(t_package); }

/** @brief The walk that is shipped, with the longest and the highest step it may be told to take. */
WalkSettings LargestStep() {
  const auto file = rclcpp::parameter_map_from_yaml_file(Share("hexapod_gait") + "/config/gait.yaml");
  std::map<std::string, rclcpp::Parameter> given;
  for (const auto& [node, parameters] : file) {
    for (const auto& parameter : parameters) {
      given[parameter.get_name()] = parameter;
    }
  }
  const auto number = [&given](const std::string& t_name) { return given.at(t_name).as_double(); };
  WalkSettings settings{.step_length = number("step_length_max"),
                        .step_height = number("step_height_max"),
                        .limits = {.length = {.least = number("step_length_min"), .most = number("step_length_max")},
                                   .height = {.least = number("step_height_min"), .most = number("step_height_max")}},
                        .swing_time = number("swing_time")};
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    settings.rests.at(leg) = {.x = given.at("rest_x").as_double_array().at(leg),
                              .y = given.at("rest_y").as_double_array().at(leg)};
  }
  return settings;
}

/** @brief The robot of the URDF: where its feet are for the angles of its joints. */
class UrdfRobot {
 public:
  UrdfRobot() {
    if (!urdf_.initFile(Share("hexapod_description") + "/urdf/Hexapod.urdf")) {
      throw std::runtime_error("the URDF cannot be read");
    }
    for (const auto leg : kLegNames) {
      // The foot hangs from the root of the URDF, where it is at rest: from there to the tibia it ends.
      const auto foot = Origin(*Joint(std::string{leg} + "_foot_jnt"));
      feet_on_tibiae_[std::string{leg}] = Tibia(std::string{leg}, {}).inverse() * foot.translation();
    }
  }

  /** @brief Seen from the body, metres. */
  [[nodiscard]] Eigen::Vector3d Foot(const std::string& t_leg, const std::map<std::string, double>& t_angles) const {
    return Tibia(t_leg, t_angles) * feet_on_tibiae_.at(t_leg);
  }

 private:
  [[nodiscard]] urdf::JointConstSharedPtr Joint(const std::string& t_name) const {
    auto joint = urdf_.getJoint(t_name);
    if (!joint) {
      throw std::runtime_error("the URDF has no " + t_name);
    }
    return joint;
  }

  [[nodiscard]] static Eigen::Isometry3d Origin(const urdf::Joint& t_joint) {
    const auto& pose = t_joint.parent_to_joint_origin_transform;
    return Eigen::Translation3d{pose.position.x, pose.position.y, pose.position.z} *
           Eigen::Quaterniond{pose.rotation.w, pose.rotation.x, pose.rotation.y, pose.rotation.z};
  }

  [[nodiscard]] Eigen::Isometry3d Tibia(const std::string& t_leg, const std::map<std::string, double>& t_angles) const {
    Eigen::Isometry3d reached = Eigen::Isometry3d::Identity();
    for (const std::string segment : {"_coxa_jnt", "_femur_jnt", "_tibia_jnt"}) {
      const auto joint = Joint(t_leg + segment);
      const double angle = t_angles.empty() ? 0.0 : t_angles.at(t_leg + segment);
      reached = reached * Origin(*joint) *
                Eigen::AngleAxisd{angle, Eigen::Vector3d{joint->axis.x, joint->axis.y, joint->axis.z}};
    }
    return reached;
  }

  urdf::Model urdf_;
  std::map<std::string, Eigen::Vector3d> feet_on_tibiae_;
};

/** @brief What the robot of a viewer does with the walk. */
struct Shown {
  double furthest_off{0.0}; /**< Between a foot of the walk and the same foot of the URDF. */
  std::map<std::string, Eigen::AlignedBox3d> feet;
  int poses{0};
  std::string problem; /**< The first step without a pose. */
};

Shown Walk(const std::size_t t_gait, const Drive& t_drive, const Signs& t_signs) {
  static const UrdfRobot kRobot;
  static const HexapodModel kModel{LoadRobotConfiguration(ConfigurationPath("legs.lua"))};
  const JointConvention convention{t_signs};
  const WalkPoseSolver solver{kModel, convention};
  ModelPose viewer{convention};
  GaitEngine engine{LargestStep()};
  engine.Select(t_gait);

  std::vector<std::string> motors;
  motors.reserve(kJointCount);
  for (const auto& joint : kModelJoints) {
    motors.emplace_back(joint.motor);
  }

  Shown shown;
  for (int tick = 0; tick < kTicks; ++tick) {
    engine.Advance(t_drive, kTickS);
    FootArray feet;
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      const auto foot = engine.FootInBase(leg);
      feet.at(leg) = {foot.x, foot.y, foot.z};
    }
    const WalkPose pose = solver.Solve(feet);
    if (!pose.radians) {
      shown.problem = pose.problem;
      return shown;
    }
    ++shown.poses;
    viewer.Update(motors, *pose.radians);

    std::map<std::string, double> angles;
    for (std::size_t joint = 0; joint < kJointCount; ++joint) {
      angles[std::string{kModelJoints.at(joint).joint}] = viewer.angles().at(joint);
    }
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      const std::string name{kLegNames.at(leg)};
      const Eigen::Vector3d foot = kRobot.Foot(name, angles) + Eigen::Vector3d{0.0, 0.0, solver.hip_height()};
      shown.furthest_off = std::max(shown.furthest_off, (foot - feet.at(leg)).norm());
      shown.feet[name].extend(foot);
    }
  }
  return shown;
}

Signs Same() {
  Signs signs{};
  signs.fill(1.0);
  return signs;
}

const std::map<std::string, Drive>& Ways() {
  static const std::map<std::string, Drive> kWays{{"ahead", {.ahead = 1.0}},
                                                  {"back", {.ahead = -1.0}},
                                                  {"left", {.left = 1.0}},
                                                  {"right", {.left = -1.0}},
                                                  {"turning left", {.turn = 1.0}},
                                                  {"turning right", {.turn = -1.0}},
                                                  {"a curve", {.ahead = 1.0, .left = 0.5, .turn = 0.5}},
                                                  {"another", {.ahead = -0.5, .left = -1.0, .turn = 1.0}}};
  return kWays;
}

TEST(WalkLoop, TheRobotShownPutsItsFeetWhereTheWalkPutsThem) {
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    for (const auto& [way, drive] : Ways()) {
      const std::string what = std::string{kGaits.at(gait).name} + ", " + way;
      const Shown shown = Walk(gait, drive, Same());
      EXPECT_EQ(shown.poses, kTicks) << what << ": " << shown.problem;
      EXPECT_LT(shown.furthest_off, kToleranceM) << what;
      for (const auto& [leg, places] : shown.feet) {
        // Without this a robot that stands still would pass.
        EXPECT_GT(places.sizes().z(), 0.04) << what << ": " << leg << " was never lifted";
        // The least is a foot near the point the robot turns about, 1.9 cm.
        EXPECT_GT(places.sizes().head<2>().norm(), 0.015) << what << ": " << leg << " went nowhere";
      }
    }
  }
}

TEST(WalkLoop, EachFootStaysOnItsSideAndInItsPlace) {
  // In words rather than in numbers of the walk: ahead is +x, and left is +y.
  const Shown shown = Walk(0, {.ahead = 1.0}, Same());
  for (const std::string side : {"L", "R"}) {
    EXPECT_GT(shown.feet.at(side + "_front").min().x(), 0.05);
    EXPECT_LT(shown.feet.at(side + "_back").max().x(), -0.05);
    for (const std::string place : {"_front", "_mid", "_back"}) {
      const auto& feet = shown.feet.at(side + place);
      EXPECT_GT(side == "L" ? feet.min().y() : -feet.max().y(), 0.1) << side << place;
    }
  }
}

TEST(WalkLoop, HoldsWhicheverWayTheServosTurn) {
  // Both ends read the same signs, so the robot shown walks right with any of them. That is also why it
  // cannot show that a sign is wrong.
  for (std::size_t joint = 0; joint < kJointCount; ++joint) {
    auto signs = Same();
    signs.at(joint) = -1.0;
    const Shown shown = Walk(1, {.ahead = 1.0, .turn = 0.5}, signs);
    EXPECT_EQ(shown.poses, kTicks) << shown.problem;
    EXPECT_LT(shown.furthest_off, kToleranceM) << kModelJoints.at(joint).joint;
  }
}

}  // namespace
