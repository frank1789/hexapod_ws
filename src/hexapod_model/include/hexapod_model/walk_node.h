/**
 * @file walk_node.h
 * @brief Works out the angles of the walk as it comes.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_MODEL_WALK_NODE_H_
#define HEXAPOD_MODEL_WALK_NODE_H_

#include <rclcpp/rclcpp.hpp>

#include "hexapod_model/walk_pose.h"
#include "hexapod_msgs/msg/gait_state.hpp"
#include "sensor_msgs/msg/joint_state.hpp"

namespace hexapod::model {

/**
 * @brief The inverse kinematics as a node.
 *
 * ```
 * gait/state -> gait/joint_angles   (motor names, radians, pi/2 at rest: as joint_command)
 * ```
 *
 * It moves nothing. The bridge decides whether these angles go on to
 * `joint_command`. Feet without a solution give no message, never an old or a
 * clamped one: that silence is what stops the robot.
 */
class WalkNode : public rclcpp::Node {
 public:
  /**
   * @throws std::invalid_argument if a parameter is out of range
   * @throws std::runtime_error if the lengths of the legs cannot be read
   */
  explicit WalkNode(const rclcpp::NodeOptions& t_options = rclcpp::NodeOptions());

 private:
  void OnGaitState(const hexapod_msgs::msg::GaitState& t_message);

  WalkPoseSolver solver_;
  rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr angles_publisher_;
  rclcpp::Subscription<hexapod_msgs::msg::GaitState>::SharedPtr gait_subscriber_;
};

}  // namespace hexapod::model

#endif  // HEXAPOD_MODEL_WALK_NODE_H_
