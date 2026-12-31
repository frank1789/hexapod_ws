/**
 * @file walk_node.cc
 * @brief Works out the angles of the walk as it comes.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_model/walk_node.h"

#include <cstddef>
#include <string>
#include <vector>

#include "configuration_loader.h"

namespace hexapod::model {

namespace {

const std::string kTopicState{"gait/state"};
const std::string kTopicAngles{"gait/joint_angles"};

/** @brief Only the newest place of the feet matters. */
constexpr int kDepth{1};

/** @brief The walk comes fifty times a second: what is wrong with it is said once in this many milliseconds. */
constexpr int kLogThrottleMs{2000};

/** @brief The file is a parameter: another chassis is another script, not another build. */
WalkPoseSolver ReadSolver(rclcpp::Node& t_node) {
  const auto path = ConfigurationPath(t_node.declare_parameter<std::string>("legs_script", "legs.lua"));
  RCLCPP_INFO(t_node.get_logger(), "the lengths of the legs are in %s", path.c_str());
  return WalkPoseSolver{HexapodModel{LoadRobotConfiguration(path)},
                        JointConvention{t_node.declare_parameter<std::vector<double>>("joint_signs")},
                        LoadBodyPivot(path)};
}

}  // namespace

WalkNode::WalkNode(const rclcpp::NodeOptions& t_options)
    : rclcpp::Node("hexapod_model", t_options), solver_{ReadSolver(*this)} {
  angles_publisher_ = create_publisher<sensor_msgs::msg::JointState>(kTopicAngles, rclcpp::QoS(kDepth));
  gait_subscriber_ = create_subscription<hexapod_msgs::msg::GaitState>(
      kTopicState, rclcpp::QoS(kDepth),
      [this](const hexapod_msgs::msg::GaitState& t_message) { OnGaitState(t_message); });
  RCLCPP_INFO(get_logger(), "working out the walk with the hips %.1f cm above the ground",
              solver_.hip_height() * 100.0);
}

void WalkNode::OnGaitState(const hexapod_msgs::msg::GaitState& t_message) {
  FootArray feet;
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    feet.at(leg) = {t_message.foot_x.at(leg), t_message.foot_y.at(leg), t_message.foot_z.at(leg)};
  }
  const WalkPose pose = solver_.Solve(feet, {.ahead = t_message.body_x,
                                             .left = t_message.body_y,
                                             .up = t_message.body_z,
                                             .roll = t_message.body_roll,
                                             .pitch = t_message.body_pitch,
                                             .yaw = t_message.body_yaw});
  if (!pose.radians) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "no pose for this step: %s",
                          pose.problem.c_str());
    return;
  }

  sensor_msgs::msg::JointState message;
  message.header.stamp = now();
  message.name.reserve(kJointCount);
  for (const ModelJoint& joint : kModelJoints) {
    message.name.emplace_back(joint.motor);
  }
  message.position.assign(pose.radians->begin(), pose.radians->end());
  angles_publisher_->publish(message);
}

}  // namespace hexapod::model
