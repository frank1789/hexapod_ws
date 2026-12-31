/**
 * @file test_walk_node.cpp
 * @brief What the node says for a step, and that it says nothing for one it cannot solve.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <limits>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "configuration_loader.h"
#include "hexapod_model/walk_node.h"
#include "hexapod_model/walk_pose.h"

namespace {

using hexapod::model::kJointCount;
using hexapod::model::kModelJoints;
using hexapod::model::kRestRadians;
using hexapod::model::WalkNode;
using hexapod_msgs::msg::GaitState;
using sensor_msgs::msg::JointState;
using namespace std::chrono_literals;

rclcpp::NodeOptions Shipped() {
  return rclcpp::NodeOptions().arguments({"--ros-args", "--params-file", CONFIGURATION});
}

class WalkNodeTest : public testing::Test {
 protected:
  static void SetUpTestSuite() { rclcpp::init(0, nullptr); }
  static void TearDownTestSuite() { rclcpp::shutdown(); }

  void SetUp() override {
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    while ((steps_->get_subscription_count() == 0 || angles_->get_publisher_count() == 0) &&
           std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(2ms);
    }
  }

  void Spin(const std::chrono::milliseconds t_time, const std::size_t t_enough) {
    const auto deadline = std::chrono::steady_clock::now() + t_time;
    while (heard_.size() < t_enough && std::chrono::steady_clock::now() < deadline) {
      rclcpp::spin_some(walk_);
      rclcpp::spin_some(client_);
      std::this_thread::sleep_for(2ms);
    }
  }

  static GaitState Standing() {
    GaitState state;
    state.foot_x = {0.1386, 0.0, -0.1386, 0.1386, 0.0, -0.1386};
    state.foot_y = {0.1389, 0.1718, 0.1389, -0.1389, -0.1718, -0.1389};
    return state;
  }

  std::vector<JointState> heard_;
  std::shared_ptr<WalkNode> walk_ = std::make_shared<WalkNode>(Shipped());
  rclcpp::Node::SharedPtr client_ = std::make_shared<rclcpp::Node>("client");
  rclcpp::Publisher<GaitState>::SharedPtr steps_ = client_->create_publisher<GaitState>("/gait/state", 1);
  rclcpp::Subscription<JointState>::SharedPtr angles_ = client_->create_subscription<JointState>(
      "/gait/joint_angles", 10, [this](const JointState& t_message) { heard_.push_back(t_message); });
};

TEST_F(WalkNodeTest, SaysEveryServoOnceForAStep) {
  auto step = Standing();
  step.foot_z.at(3) = 0.03;
  steps_->publish(step);
  Spin(10s, 1);
  ASSERT_EQ(heard_.size(), 1U);
  const JointState& angles = heard_.front();
  ASSERT_EQ(angles.name.size(), kJointCount);
  ASSERT_EQ(angles.position.size(), kJointCount);
  EXPECT_EQ((std::set<std::string>{angles.name.begin(), angles.name.end()}).size(), kJointCount);
  for (std::size_t joint = 0; joint < kJointCount; ++joint) {
    EXPECT_EQ(angles.name.at(joint), kModelJoints.at(joint).motor);
    const bool lifted = angles.name.at(joint) == "R_femurA" || angles.name.at(joint) == "R_tibiaA";
    // The resting places are given to a tenth of a millimetre: up to a degree at a joint.
    EXPECT_EQ(std::abs(angles.position.at(joint) - kRestRadians) > 0.1, lifted) << angles.name.at(joint);
  }
  EXPECT_NE(angles.header.stamp.sec, 0);
}

TEST_F(WalkNodeTest, SaysNothingForAStepWithoutASolution) {
  auto far = Standing();
  far.foot_x.at(0) = 0.6;
  auto broken = Standing();
  broken.foot_z.at(5) = std::numeric_limits<double>::quiet_NaN();
  for (const auto& step : {far, broken}) {
    steps_->publish(step);
    Spin(300ms, 1);
    EXPECT_TRUE(heard_.empty()) << "neither the last pose nor a clamped one";
  }
  steps_->publish(Standing());
  Spin(10s, 1);
  EXPECT_EQ(heard_.size(), 1U) << "and it goes on with the next one it can solve";
}

TEST_F(WalkNodeTest, TakesTheMoveOfTheBody) {
  const auto angles = [this](const GaitState& t_step) {
    heard_.clear();
    steps_->publish(t_step);
    Spin(10s, 1);
    return heard_.empty() ? std::vector<double>{} : heard_.front().position;
  };
  const auto level = angles(Standing());
  ASSERT_EQ(level.size(), kJointCount);
  constexpr std::size_t kLeftMiddleFemur{4};
  constexpr std::size_t kRightMiddleFemur{13};
  auto step = Standing();
  step.body_yaw = 0.1;
  const auto twisted = angles(step);
  step = Standing();
  step.body_z = -0.03;
  const auto low = angles(step);
  step = Standing();
  step.body_roll = 0.1;
  const auto rolled = angles(step);
  step = Standing();
  step.body_pitch = 0.1;
  const auto pitched = angles(step);
  for (const auto& moved : {twisted, low, rolled, pitched}) {
    ASSERT_EQ(moved.size(), kJointCount);
  }
  // The body turns to the left, so every leg turns back to the right under it: with coxae mirrored
  // between the sides, one way on the left and the other on the right.
  EXPECT_GT(std::abs(twisted.at(3) - level.at(3)), 0.1);
  EXPECT_LT((twisted.at(3) - level.at(3)) * (twisted.at(12) - level.at(12)), 0.0);
  // Lower, both sides bend alike; rolled, one stretches and the other bends.
  const auto change = [&level](const std::vector<double>& t_moved, const std::size_t t_joint) {
    return t_moved.at(t_joint) - level.at(t_joint);
  };
  EXPECT_GT(change(low, kLeftMiddleFemur) * change(low, kRightMiddleFemur), 0.0);
  EXPECT_LT(change(rolled, kLeftMiddleFemur) * change(rolled, kRightMiddleFemur), 0.0);
  EXPECT_GT(change(rolled, kRightMiddleFemur) * change(low, kRightMiddleFemur), 0.0) << "the right side goes down";
  // Pitched, the front and the back differ instead.
  EXPECT_LT(change(pitched, 1) * change(pitched, 7), 0.0);

  step = Standing();
  step.body_z = 0.3;
  heard_.clear();
  steps_->publish(step);
  Spin(300ms, 1);
  EXPECT_TRUE(heard_.empty()) << "a body out of reach gives no pose either";
}

// Each move has another size, so that none can be taken for another.
TEST_F(WalkNodeTest, HandsEveryMoveOfTheBodyToTheSolver) {
  using hexapod::model::ConfigurationPath;
  const auto legs = ConfigurationPath("legs.lua");
  const hexapod::model::WalkPoseSolver solver{
      hexapod::model::HexapodModel{hexapod::model::LoadRobotConfiguration(legs)},
      hexapod::model::JointConvention{walk_->get_parameter("joint_signs").as_double_array()},
      hexapod::model::LoadBodyPivot(legs)};
  auto step = Standing();
  step.body_x = 0.02;
  step.body_y = -0.015;
  step.body_z = -0.01;
  step.body_roll = 0.03;
  step.body_pitch = -0.05;
  step.body_yaw = 0.07;
  hexapod::model::FootArray feet;
  for (std::size_t leg = 0; leg < feet.size(); ++leg) {
    feet.at(leg) = {step.foot_x.at(leg), step.foot_y.at(leg), step.foot_z.at(leg)};
  }
  const auto expected =
      solver.Solve(feet, {.ahead = 0.02, .left = -0.015, .up = -0.01, .roll = 0.03, .pitch = -0.05, .yaw = 0.07});
  ASSERT_TRUE(expected.radians) << expected.problem;
  steps_->publish(step);
  Spin(10s, 1);
  ASSERT_EQ(heard_.size(), 1U);
  for (std::size_t joint = 0; joint < kJointCount; ++joint) {
    EXPECT_NEAR(heard_.front().position.at(joint), expected.radians->at(joint), 1e-12) << kModelJoints.at(joint).motor;
  }

  step = Standing();
  step.body_x = 0.3;
  heard_.clear();
  steps_->publish(step);
  Spin(300ms, 1);
  EXPECT_TRUE(heard_.empty()) << "pushed out of reach there is no pose";
}

TEST_F(WalkNodeTest, DoesNotStartWithoutTheSigns) {
  walk_.reset();
  EXPECT_ANY_THROW(WalkNode{});
  EXPECT_ANY_THROW(WalkNode{Shipped().append_parameter_override("joint_signs", std::vector<double>{1.0})});
  EXPECT_ANY_THROW(WalkNode{Shipped().append_parameter_override("legs_script", "none.lua")});
}

}  // namespace
