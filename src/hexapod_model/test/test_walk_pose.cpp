/**
 * @file test_walk_pose.cpp
 * @brief Feet that have a pose, and feet that must not get one.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <Eigen/Geometry>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>

#include "configuration_loader.h"
#include "hexapod_model/walk_pose.h"

namespace {

using hexapod::model::BodyMove;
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
using hexapod::model::LoadBodyPivot;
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

double Pivot() { return LoadBodyPivot(ConfigurationPath("legs.lua")); }

WalkPoseSolver Solver(const Signs& t_signs = Same()) {
  return WalkPoseSolver{Shipped(), JointConvention{t_signs}, Pivot()};
}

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
  const WalkPose pose =
      WalkPoseSolver{HexapodModel{configuration}, JointConvention{Same()}, Pivot()}.Solve(FeetOf(joints));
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
  EXPECT_THROW((WalkPoseSolver{HexapodModel{{}}, JointConvention{Same()}, Pivot()}), std::invalid_argument);
}

TEST(WalkPose, RefusesAPivotThatIsNoNumber) {
  EXPECT_THROW((WalkPoseSolver{Shipped(), JointConvention{Same()}, std::numeric_limits<double>::quiet_NaN()}),
               std::invalid_argument);
}

/** @brief A place of the rig, whose X is ahead, whose Y is up and whose Z is to the right, in the axes of the walk. */
Eigen::Vector3d FromRig(const Eigen::Vector3d& t_place) { return {t_place.x(), -t_place.z(), t_place.y()}; }

/** @brief What `rotateX`, `rotateY` and `rotateZ` of a Maya control do to a point: in this order, about fixed axes. */
Eigen::Vector3d TurnedByMaya(const Eigen::Vector3d& t_rotate, const Eigen::Vector3d& t_point) {
  Eigen::Vector3d point = t_point;
  for (const Eigen::Index axis : {0, 1, 2}) {
    point = Eigen::AngleAxisd{t_rotate(axis), Eigen::Vector3d::Unit(axis)} * point;
  }
  return point;
}

// Maya turns a control first and then moves it, along axes that did not turn with it.
TEST(WalkPose, TheBodyTurnsAndMovesAsTheRigDoes) {
  const Eigen::Vector3d rotate{0.17, 0.26, -0.13};
  const Eigen::Vector3d translate{0.02, -0.03, 0.01};
  const BodyMove move{.ahead = translate.x(),
                      .left = -translate.z(),
                      .up = translate.y(),
                      .roll = rotate.x(),
                      .pitch = -rotate.z(),
                      .yaw = rotate.y()};
  const BodyPose body = Solver().Moved(move);
  const Eigen::Vector3d pivot{0.0, 0.0, Pivot()};
  const Eigen::Vector3d at_rest{0.0, 0.0, Solver().hip_height()};
  for (const Eigen::Vector3d& on_the_rig :
       {Eigen::Vector3d{0.0876, 0.0, 0.0}, Eigen::Vector3d{0.0, 0.03, 0.0}, Eigen::Vector3d{0.0, 0.0, 0.0699}}) {
    // The point as the control carries it, seen from what it turns about.
    const Eigen::Vector3d expected = at_rest + pivot + FromRig(TurnedByMaya(rotate, on_the_rig) + translate);
    const Eigen::Vector3d reached = body.position() + body.orientation() * (pivot + FromRig(on_the_rig));
    EXPECT_LT((reached - expected).norm(), 1e-9) << on_the_rig.transpose();
  }
}

TEST(WalkPose, EachMoveOfTheBodyGoesTheWayItSays) {
  const auto solver = Solver();
  const Eigen::Vector3d hips{0.0, 0.0, 0.0};
  const Eigen::Vector3d ahead{0.1, 0.0, 0.0};
  const Eigen::Vector3d left{0.0, 0.1, 0.0};
  const auto place = [&solver](const BodyMove& t_move, const Eigen::Vector3d& t_point) -> Eigen::Vector3d {
    const BodyPose body = solver.Moved(t_move);
    return body.position() + body.orientation() * t_point;
  };
  EXPECT_NEAR(place({.ahead = 0.02}, hips).x(), 0.02, 1e-9);
  EXPECT_NEAR(place({.left = 0.02}, hips).y(), 0.02, 1e-9) << "the left is +y";
  EXPECT_NEAR(place({.up = 0.02}, ahead).z(), solver.hip_height() + 0.02, 1e-9);
  EXPECT_GT(place({.roll = 0.1}, left).z(), solver.hip_height() + 0.009) << "the left side up";
  EXPECT_LT(place({.pitch = 0.1}, ahead).z(), solver.hip_height() - 0.009) << "the front down";
  EXPECT_GT(place({.yaw = 0.1}, ahead).y(), 0.009) << "to the left";
}

TEST(WalkPose, TheFeetStayWhereTheyAreWhateverTheBodyDoes) {
  const FootArray feet = FeetOf(Rest());
  for (const BodyMove& move :
       {BodyMove{.ahead = 0.03}, BodyMove{.ahead = -0.03}, BodyMove{.left = 0.03}, BodyMove{.left = -0.03},
        BodyMove{.up = 0.03}, BodyMove{.up = -0.05}, BodyMove{.roll = 0.15}, BodyMove{.pitch = -0.15},
        BodyMove{.yaw = 0.26},
        BodyMove{.ahead = 0.01, .left = -0.01, .up = 0.01, .roll = -0.1, .pitch = 0.1, .yaw = -0.2}}) {
    const WalkPose pose = Solver().Solve(feet, move);
    ASSERT_TRUE(pose.radians) << pose.problem;
    JointArray joints;
    double most = 0.0;
    for (std::size_t joint = 0; joint < kJointCount; ++joint) {
      const double angle = pose.radians->at(joint) - kRestRadians;
      joints.at(joint / 3)(static_cast<Eigen::Index>(joint % 3)) = angle;
      most = std::max(most, std::abs(angle));
    }
    EXPECT_GT(most, 0.1) << "the legs have to move for it";
    FootArray reached;
    Shipped().FeetFromJoints(Solver().Moved(move), joints, &reached);
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      EXPECT_LT((reached.at(leg) - feet.at(leg)).norm(), 1e-9) << leg;
    }
  }
}

TEST(WalkPose, ABodyThatIsNowhereGivesNoPose) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  for (const BodyMove& move :
       {BodyMove{.ahead = nan}, BodyMove{.left = nan}, BodyMove{.up = nan}, BodyMove{.roll = nan},
        BodyMove{.pitch = nan}, BodyMove{.yaw = nan}, BodyMove{.up = std::numeric_limits<double>::infinity()}}) {
    const WalkPose pose = Solver().Solve(FeetOf(Rest()), move);
    EXPECT_FALSE(pose.radians);
    EXPECT_NE(pose.problem.find("body"), std::string::npos) << pose.problem;
  }
  for (const BodyMove& move : {BodyMove{.ahead = 0.2}, BodyMove{.left = -0.2}, BodyMove{.up = 0.2}}) {
    EXPECT_FALSE(Solver().Solve(FeetOf(Rest()), move).radians) << "nor one out of reach, clamped";
  }
}

}  // namespace
