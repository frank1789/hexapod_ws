/**
 * @file test_model_pose.cpp
 * @brief The pose asked of the servos, under the names of the URDF.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <limits>
#include <numbers>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "hexapod_model/model_pose.h"

namespace {

using hexapod::model::JointConvention;
using hexapod::model::kJointCount;
using hexapod::model::kModelJoints;
using hexapod::model::ModelPose;

constexpr double kRest{std::numbers::pi / 2.0};
constexpr double kQuarter{std::numbers::pi / 4.0};
constexpr double kTolerance{1e-12};
constexpr double kFirst{0.1};
constexpr double kSecond{0.2};
constexpr double kThird{0.3};
constexpr double kNoSign{0.5};
constexpr double kRestDegrees{90.0};
constexpr double kQuarterDegrees{45.0};
constexpr double kStraightDegrees{180.0};
constexpr double kDegreesTolerance{1e-9};

std::array<double, kJointCount> Signs(const double t_sign) {
  std::array<double, kJointCount> signs{};
  signs.fill(t_sign);
  return signs;
}

std::size_t IndexOf(const std::string& t_joint) {
  const auto* const found = std::ranges::find(kModelJoints, t_joint, &hexapod::model::ModelJoint::joint);
  EXPECT_NE(found, kModelJoints.end()) << t_joint;
  return static_cast<std::size_t>(found - kModelJoints.begin());
}

TEST(ModelJoints, EveryMotorHasItsOwnJoint) {
  std::set<std::string_view> motors;
  std::set<std::string_view> joints;
  for (const auto& joint : kModelJoints) {
    motors.insert(joint.motor);
    joints.insert(joint.joint);
  }
  EXPECT_EQ(motors.size(), kJointCount);
  EXPECT_EQ(joints.size(), kJointCount);
}

// Swapping two motors in the table changes who commands and who shows alike, so no pose shown
// would look wrong: only the words of the owner, tools/maya/README.md, can be held against it.
TEST(ModelJoints, AreTheTableTheOwnerGave) {
  std::size_t index = 0;
  for (const std::string side : {"L", "R"}) {
    for (const auto& [letter, place] : {std::pair{"A", "front"}, std::pair{"B", "mid"}, std::pair{"C", "back"}}) {
      for (const std::string segment : {"coxa", "femur", "tibia"}) {
        EXPECT_EQ(kModelJoints.at(index).motor, std::string{side}.append("_").append(segment).append(letter));
        EXPECT_EQ(kModelJoints.at(index).joint,
                  std::string{side}.append("_").append(place).append("_").append(segment).append("_jnt"));
        ++index;
      }
    }
  }
}

TEST(ModelJoints, AIsTheFrontLegAndCTheBackOne) {
  const ModelPose rest{JointConvention{Signs(1.0)}};
  ModelPose pose{JointConvention{Signs(1.0)}};
  pose.Update(std::vector<std::string>{"L_coxaA", "R_tibiaC", "R_femurB"},
              std::vector<double>{kRest + kFirst, kRest + kSecond, kRest + kThird});
  EXPECT_NEAR(pose.angles().at(IndexOf("L_front_coxa_jnt")), kFirst, kTolerance);
  EXPECT_NEAR(pose.angles().at(IndexOf("R_back_tibia_jnt")), kSecond, kTolerance);
  EXPECT_NEAR(pose.angles().at(IndexOf("R_mid_femur_jnt")), kThird, kTolerance);
  EXPECT_EQ(pose.angles().at(IndexOf("L_back_coxa_jnt")), rest.angles().at(IndexOf("L_back_coxa_jnt")));
}

TEST(ModelPose, StandsAtRestUntilAPoseArrives) {
  const ModelPose pose{JointConvention{Signs(1.0)}};
  for (const double angle : pose.angles()) {
    EXPECT_EQ(angle, 0.0);
  }
}

TEST(ModelPose, CentresTheAngleAndTurnsItByItsSign) {
  auto signs = Signs(1.0);
  signs.at(IndexOf("L_front_femur_jnt")) = -1.0;
  ModelPose pose{JointConvention{signs}};
  pose.Update(std::vector<std::string>{"L_coxaA", "L_femurA", "L_tibiaA"},
              std::vector<double>{kRest, kRest + kQuarter, 0.0});
  EXPECT_NEAR(pose.angles().at(IndexOf("L_front_coxa_jnt")), 0.0, kTolerance);
  EXPECT_NEAR(pose.angles().at(IndexOf("L_front_femur_jnt")), -kQuarter, kTolerance);
  EXPECT_NEAR(pose.angles().at(IndexOf("L_front_tibia_jnt")), -kRest, kTolerance);
}

TEST(ModelPose, ReadsNinetyDegreesUntilAPoseArrives) {
  const ModelPose pose{JointConvention{Signs(-1.0)}};
  for (const double degrees : pose.commanded_degrees()) {
    EXPECT_EQ(degrees, kRestDegrees);
  }
}

TEST(ModelPose, KeepsTheDegreesAsCommandedWhateverTheSign) {
  // Every sign is turned: the URDF bends the other way, the command does not.
  ModelPose pose{JointConvention{Signs(-1.0)}};
  pose.Update(std::vector<std::string>{"L_coxaA", "R_femurB", "R_tibiaC"},
              std::vector<double>{kRest + kQuarter, 0.0, std::numbers::pi});
  EXPECT_NEAR(pose.commanded_degrees().at(IndexOf("L_front_coxa_jnt")), kRestDegrees + kQuarterDegrees,
              kDegreesTolerance);
  EXPECT_NEAR(pose.commanded_degrees().at(IndexOf("R_mid_femur_jnt")), 0.0, kDegreesTolerance);
  EXPECT_NEAR(pose.commanded_degrees().at(IndexOf("R_back_tibia_jnt")), kStraightDegrees, kDegreesTolerance);
  // A joint the message did not name still reads rest.
  EXPECT_EQ(pose.commanded_degrees().at(IndexOf("L_mid_coxa_jnt")), kRestDegrees);
  EXPECT_NEAR(pose.angles().at(IndexOf("L_front_coxa_jnt")), -kQuarter, kTolerance);
}

TEST(ModelPose, KeepsTheJointsAMessageDoesNotName) {
  ModelPose pose{JointConvention{Signs(1.0)}};
  pose.Update(std::vector<std::string>{"R_coxaB"}, std::vector<double>{kRest + kQuarter});
  pose.Update(std::vector<std::string>{"R_femurB"}, std::vector<double>{kRest - kQuarter});
  EXPECT_NEAR(pose.angles().at(IndexOf("R_mid_coxa_jnt")), kQuarter, kTolerance);
  EXPECT_NEAR(pose.angles().at(IndexOf("R_mid_femur_jnt")), -kQuarter, kTolerance);
}

TEST(ModelPose, AWrongMessageChangesNothing) {
  ModelPose pose{JointConvention{Signs(1.0)}};
  const std::vector<std::string> unknown{"L_coxaA", "L_coxaD"};
  EXPECT_THROW(pose.Update(unknown, std::vector<double>{0.0, 0.0}), std::invalid_argument);
  const std::vector<std::string> known{"L_coxaA", "L_femurA"};
  EXPECT_THROW(pose.Update(known, std::vector<double>{0.0}), std::invalid_argument);
  EXPECT_THROW(pose.Update(known, std::vector<double>{0.0, std::numeric_limits<double>::quiet_NaN()}),
               std::invalid_argument);
  for (const double angle : pose.angles()) {
    EXPECT_EQ(angle, 0.0);
  }
  for (const double degrees : pose.commanded_degrees()) {
    EXPECT_EQ(degrees, kRestDegrees);
  }
}

TEST(JointConvention, CommandsWhatItWouldShow) {
  auto signs = Signs(1.0);
  signs.at(1) = -1.0;
  const JointConvention convention{signs};
  EXPECT_NEAR(convention.ToCommand(0, kQuarter), kRest + kQuarter, kTolerance);
  EXPECT_NEAR(convention.ToCommand(1, kQuarter), kRest - kQuarter, kTolerance);
  EXPECT_NEAR(convention.ToModel(0, convention.ToCommand(0, kFirst)), kFirst, kTolerance);
  EXPECT_NEAR(convention.ToModel(1, convention.ToCommand(1, kFirst)), kFirst, kTolerance);
}

TEST(JointConvention, RefusesSignsThatAreNotEighteenOnes) {
  EXPECT_THROW((JointConvention{std::vector<double>{1.0, -1.0}}), std::invalid_argument);
  auto signs = Signs(1.0);
  signs.back() = kNoSign;
  EXPECT_THROW((JointConvention{signs}), std::invalid_argument);
}

}  // namespace
