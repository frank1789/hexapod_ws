/**
 * @file test_walk_angles.cpp
 * @brief What the bridge takes for a pose of the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

#include "hexapod_bridge/walk_angles.h"

namespace {

using hexapod::bridge::CheckWalkAngles;

struct Pose {
  std::vector<std::string> names;
  std::vector<double> radians;
};

Pose Whole() {
  Pose pose;
  for (const std::string side : {"L_", "R_"}) {
    for (const std::string segment : {"coxa", "femur", "tibia"}) {
      for (const std::string leg : {"A", "B", "C"}) {
        pose.names.push_back(std::string{side}.append(segment).append(leg));
        pose.radians.push_back(1.5);
      }
    }
  }
  return pose;
}

TEST(WalkAngles, TakesAWholePoseUpToBothEnds) {
  auto pose = Whole();
  pose.radians.front() = 0.0;
  pose.radians.back() = std::numbers::pi;
  EXPECT_NO_THROW(CheckWalkAngles(pose.names, pose.radians));
}

TEST(WalkAngles, RefusesAnythingLess) {
  auto pose = Whole();
  pose.names.pop_back();
  EXPECT_THROW(CheckWalkAngles(pose.names, pose.radians), std::invalid_argument) << "an angle without a name";
  pose.radians.pop_back();
  EXPECT_THROW(CheckWalkAngles(pose.names, pose.radians), std::invalid_argument) << "a motor missing";
  EXPECT_THROW(CheckWalkAngles({}, {}), std::invalid_argument);
  for (const std::string name : {"", "L_coxaA"}) {
    pose = Whole();
    pose.names.back() = name;
    EXPECT_THROW(CheckWalkAngles(pose.names, pose.radians), std::invalid_argument) << name;
  }
}

TEST(WalkAngles, RefusesAnAngleNoServoHas) {
  for (const double bad : {-0.001, std::numbers::pi + 0.001, std::numeric_limits<double>::quiet_NaN(),
                           std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()}) {
    auto pose = Whole();
    pose.radians.at(7) = bad;
    EXPECT_THROW(CheckWalkAngles(pose.names, pose.radians), std::invalid_argument) << bad;
  }
}

}  // namespace
