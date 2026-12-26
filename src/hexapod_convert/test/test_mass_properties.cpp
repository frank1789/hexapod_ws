/**
 * @file test_mass_properties.cpp
 * @brief How bodies move, add up, and when they stop being bodies.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <array>
#include <numbers>

#include "hexapod_convert/mass_properties.h"

namespace {

using hexapod::convert::Combined;
using hexapod::convert::MassProperties;
using hexapod::convert::Moved;
using hexapod::convert::PhysicalDefect;
using hexapod::convert::Pose;
using hexapod::convert::RotationFromRpy;
using hexapod::convert::Scaled;
using hexapod::convert::SolidCube;

constexpr double kTight{1e-12};
constexpr double kHeavy{3.0};
constexpr double kHalf{0.5};
constexpr double kFemurMass{0.1};
constexpr double kFemurXx{0.00015};
constexpr double kFemurYy{0.00007};
constexpr double kFemurZz{0.00022};
constexpr double kFemurXy{0.00007};
constexpr double kFemurXz{0.00003};
constexpr double kFemurYz{-0.00005};

MassProperties Diagonal(double t_mass, double t_x, double t_y, double t_z) {
  MassProperties body{.mass = t_mass};
  body.inertia.diagonal() << t_x, t_y, t_z;
  return body;
}

TEST(MassProperties, RpyTurnsAboutFixedAxesXThenYThenZ) {
  const double quarter = std::numbers::pi / 2.0;
  // Yaw alone carries x onto y.
  EXPECT_TRUE(
      (RotationFromRpy({0.0, 0.0, quarter}) * Eigen::Vector3d::UnitX()).isApprox(Eigen::Vector3d::UnitY(), kTight));
  // Roll first, about x, then yaw about the fixed z: z goes to -y, then to x.
  EXPECT_TRUE(
      (RotationFromRpy({quarter, 0.0, quarter}) * Eigen::Vector3d::UnitZ()).isApprox(Eigen::Vector3d::UnitX(), kTight));
}

TEST(MassProperties, ACubeHasOneMomentAboutEveryAxis) {
  const MassProperties cube = SolidCube(6.0, 2.0);
  EXPECT_DOUBLE_EQ(cube.mass, 6.0);
  EXPECT_TRUE(cube.inertia.isApprox(4.0 * Eigen::Matrix3d::Identity(), kTight));
}

TEST(MassProperties, TwoPointsMakeADumbbell) {
  MassProperties left{.mass = 1.0};
  left.centre = {-1.0, 0.0, 0.0};
  MassProperties right{.mass = kHeavy};
  right.centre = {1.0, 0.0, 0.0};
  const std::array<MassProperties, 2> both{left, right};

  const MassProperties whole = Combined(both);

  EXPECT_DOUBLE_EQ(whole.mass, 4.0);
  EXPECT_TRUE(whole.centre.isApprox(Eigen::Vector3d{0.5, 0.0, 0.0}, kTight));
  // 1 kg at 1.5 m and 3 kg at 0.5 m from the centre: 2.25 + 0.75, about y and z only.
  EXPECT_NEAR(whole.inertia(0, 0), 0.0, kTight);
  EXPECT_NEAR(whole.inertia(1, 1), 3.0, kTight);
  EXPECT_NEAR(whole.inertia(2, 2), 3.0, kTight);
}

TEST(MassProperties, NothingCombinedWeighsNothing) { EXPECT_DOUBLE_EQ(Combined({}).mass, 0.0); }

TEST(MassProperties, MovingTurnsTheTensorWithTheBody) {
  const MassProperties body = Diagonal(1.0, 1.0, 2.0, 2.5);
  const Pose pose{.translation = {0.1, 0.2, 0.3}, .rotation = RotationFromRpy({0.0, 0.0, std::numbers::pi / 2.0})};

  const MassProperties moved = Moved(body, pose);

  EXPECT_TRUE(moved.centre.isApprox(pose.translation, kTight));
  // What was about x is now about y.
  EXPECT_NEAR(moved.inertia(0, 0), 2.0, kTight);
  EXPECT_NEAR(moved.inertia(1, 1), 1.0, kTight);
  EXPECT_NEAR(moved.inertia(2, 2), 2.5, kTight);
}

TEST(MassProperties, ScalingKeepsTheShape) {
  const MassProperties scaled = Scaled(Diagonal(2.0, 1.0, 1.0, 1.0), 1.5);
  EXPECT_DOUBLE_EQ(scaled.mass, 3.0);
  EXPECT_DOUBLE_EQ(scaled.inertia(0, 0), 1.5);
}

TEST(MassProperties, ARealBodyHasNoDefect) {
  EXPECT_FALSE(PhysicalDefect(Diagonal(1.0, 1.0, 2.0, 2.5)).has_value());
  // A flat plate sits exactly on the limit and is still a body.
  EXPECT_FALSE(PhysicalDefect(Diagonal(1.0, 1.0, 2.0, 3.0)).has_value());
}

TEST(MassProperties, WhatNoBodyCanHaveIsNamed) {
  EXPECT_TRUE(PhysicalDefect(Diagonal(0.0, 1.0, 1.0, 1.0)).has_value());
  EXPECT_TRUE(PhysicalDefect(Diagonal(1.0, -1.0, 1.0, 1.0)).has_value());
  // No distribution of mass puts more about one axis than about the other two together.
  EXPECT_TRUE(PhysicalDefect(Diagonal(1.0, 1.0, 1.0, 3.0)).has_value());

  MassProperties skewed = Diagonal(1.0, 1.0, 1.0, 1.0);
  skewed.inertia(0, 1) = kHalf;
  EXPECT_TRUE(PhysicalDefect(skewed).has_value());

  // Off-diagonal terms can break the inequality while every diagonal term looks fine.
  // The femur of the model as Phobos wrote it.
  MassProperties hidden = Diagonal(kFemurMass, kFemurXx, kFemurYy, kFemurZz);
  hidden.inertia(0, 1) = hidden.inertia(1, 0) = kFemurXy;
  hidden.inertia(0, 2) = hidden.inertia(2, 0) = kFemurXz;
  hidden.inertia(1, 2) = hidden.inertia(2, 1) = kFemurYz;
  EXPECT_TRUE(PhysicalDefect(hidden).has_value());
}

}  // namespace
