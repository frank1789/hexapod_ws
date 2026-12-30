/**
 * @file test_walk_pose.cpp
 * @brief Feet that have a pose, and feet that must not get one.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>

#include "configuration_loader.h"
#include "hexapod_model/walk_pose.h"

namespace {

using hexapod::model::BodyPose;
using hexapod::model::ConfigurationPath;
using hexapod::model::FootArray;
using hexapod::model::HexapodModel;
using hexapod::model::InverseKinematicsStatus;
using hexapod::model::JointArray;
using hexapod::model::JointConvention;
using hexapod::model::kJointCount;
using hexapod::model::kLegCount;
using hexapod::model::kModelJoints;
using hexapod::model::kRestRadians;
using hexapod::model::LoadRobotConfiguration;
using hexapod::model::StatusArray;
using hexapod::model::WalkPose;
using hexapod::model::WalkPoseSolver;

using Signs = std::array<double, kJointCount>;

Signs Same() {
  Signs signs{};
  signs.fill(1.0);
  return signs;
}

const HexapodModel& Shipped() {
  static const HexapodModel kModel{LoadRobotConfiguration(ConfigurationPath("legs.lua"))};
  return kModel;
}

WalkPoseSolver Solver(const Signs& t_signs = Same()) { return WalkPoseSolver{Shipped(), JointConvention{t_signs}}; }

/** @brief The feet a set of URDF angles gives, as the walk would say them. */
FootArray FeetOf(const JointArray& t_joints) {
  FootArray feet;
  Shipped().FeetFromJoints(BodyPose{{0.0, 0.0, Solver().hip_height()}, Eigen::Quaterniond::Identity()}, t_joints,
                           &feet);
  return feet;
}

JointArray Rest() {
  JointArray joints;
  joints.fill(Eigen::Vector3d::Zero());
  return joints;
}

TEST(WalkPose, TheRestOfTheModelIsNinetyDegreesEverywhere) {
  const WalkPose pose = Solver().Solve(FeetOf(Rest()));
  ASSERT_TRUE(pose.radians) << pose.problem;
  EXPECT_TRUE(pose.problem.empty());
  for (const double angle : *pose.radians) {
    EXPECT_NEAR(angle, kRestRadians, 1e-6);
  }
  EXPECT_NEAR(Solver().hip_height(), 0.117, 0.0005) << "the hips of the URDF are 11.7 cm above its feet";
}

TEST(WalkPose, EachAngleGoesToItsOwnServo) {
  // A different angle for every joint, so no two can be exchanged unseen.
  auto joints = Rest();
  for (std::size_t joint = 0; joint < kJointCount; ++joint) {
    joints.at(joint / 3)(static_cast<Eigen::Index>(joint % 3)) = 0.02 * (static_cast<double>(joint) + 1.0);
  }
  const WalkPose pose = Solver().Solve(FeetOf(joints));
  ASSERT_TRUE(pose.radians) << pose.problem;
  for (std::size_t joint = 0; joint < kJointCount; ++joint) {
    EXPECT_NEAR(pose.radians->at(joint), kRestRadians + 0.02 * (static_cast<double>(joint) + 1.0), 1e-6)
        << kModelJoints.at(joint).joint;
  }
}

TEST(WalkPose, ASignTurnsTheCommandOfThatServoAlone) {
  auto joints = Rest();
  joints.fill({0.1, 0.2, 0.3});
  auto signs = Same();
  signs.at(4) = -1.0;
  const WalkPose pose = Solver(signs).Solve(FeetOf(joints));
  ASSERT_TRUE(pose.radians) << pose.problem;
  EXPECT_NEAR(pose.radians->at(4), kRestRadians - 0.2, 1e-6);
  EXPECT_NEAR(pose.radians->at(1), kRestRadians + 0.2, 1e-6);
  EXPECT_NEAR(pose.radians->at(3), kRestRadians + 0.1, 1e-6);
}

TEST(WalkPose, AFootOutOfReachGivesNoPoseAndNamesTheLeg) {
  auto feet = FeetOf(Rest());
  feet.at(4).y() -= 0.5;
  const WalkPose pose = Solver().Solve(feet);
  EXPECT_FALSE(pose.radians);
  EXPECT_NE(pose.problem.find("R_mid"), std::string::npos) << pose.problem;
  EXPECT_NE(pose.problem.find("does not reach"), std::string::npos) << pose.problem;
}

TEST(WalkPose, AnAngleNoServoHasGivesNoPoseAndNamesTheServo) {
  // Within reach of the leg, but the coxa would have to turn by a hundred degrees.
  auto joints = Rest();
  joints.at(2).x() = 100.0 * std::numbers::pi / 180.0;
  const FootArray feet = FeetOf(joints);
  JointArray solved;
  StatusArray status{};
  Shipped().SolveJoints(BodyPose{{0.0, 0.0, Solver().hip_height()}, Eigen::Quaterniond::Identity()}, feet, &solved,
                        &status);
  ASSERT_EQ(status.at(2), InverseKinematicsStatus::LimitViolation) << "the case this test is about";
  const WalkPose pose = Solver().Solve(feet);
  EXPECT_FALSE(pose.radians) << "nor clamped to 180";
  EXPECT_NE(pose.problem.find("L_coxaC"), std::string::npos) << pose.problem;
  EXPECT_NE(pose.problem.find("190.0"), std::string::npos) << pose.problem;
}

TEST(WalkPose, ALimitNarrowerThanTheServoCountsToo) {
  auto configuration = LoadRobotConfiguration(ConfigurationPath("legs.lua"));
  configuration.at(3).geometry.joint_max = 0.1;
  auto joints = Rest();
  joints.at(3).y() = 0.2;
  const WalkPose pose = WalkPoseSolver{HexapodModel{configuration}, JointConvention{Same()}}.Solve(FeetOf(joints));
  EXPECT_FALSE(pose.radians);
  EXPECT_NE(pose.problem.find("R_front"), std::string::npos) << pose.problem;
}

TEST(WalkPose, AFootThatIsNoNumberGivesNoPose) {
  for (const double bad : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      for (Eigen::Index axis = 0; axis < 3; ++axis) {
        auto feet = FeetOf(Rest());
        feet.at(leg)(axis) = bad;
        const WalkPose pose = Solver().Solve(feet);
        EXPECT_FALSE(pose.radians) << leg << axis;
        EXPECT_NE(pose.problem.find("no number"), std::string::npos) << pose.problem;
      }
    }
  }
}

TEST(WalkPose, RefusesAModelWithoutLengths) {
  EXPECT_THROW((WalkPoseSolver{HexapodModel{{}}, JointConvention{Same()}}), std::invalid_argument);
}

}  // namespace
