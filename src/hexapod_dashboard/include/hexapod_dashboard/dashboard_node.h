/**
 * @file dashboard_node.h
 * @brief Gives a viewer what the robot does not publish by itself.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_DASHBOARD_DASHBOARD_NODE_H_
#define HEXAPOD_DASHBOARD_DASHBOARD_NODE_H_

#include <chrono>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <string>

#include "foxglove_msgs/msg/image_annotations.hpp"
#include "hexapod_dashboard/hud.h"
#include "hexapod_dashboard/model_pose.h"
#include "hexapod_msgs/msg/gait_state.hpp"
#include "hexapod_msgs/msg/joypad_state.hpp"
#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "std_msgs/msg/bool.hpp"

namespace hexapod::dashboard {

/**
 * @brief The robot, made readable for Foxglove.
 *
 * ```
 * joint_command                                  -> joint_states
 * motion_enabled, servo_ready, gait/state,
 * joypad/state, the camera_info of the camera    -> dashboard/hud
 * ```
 *
 * It only listens: nothing it publishes is read by the bridge, the walk or the
 * servos. `joint_states` is the pose that was asked for, not one that was
 * measured: the servos report nothing.
 */
class DashboardNode : public rclcpp::Node {
 public:
  /**
   * @throws std::invalid_argument if a parameter is out of range
   */
  DashboardNode();

 private:
  using Clock = std::chrono::steady_clock;

  /** @brief A value and when it arrived. */
  template <typename Value>
  struct Dated {
    Value value;
    Clock::time_point at;
  };

  struct PictureSize {
    double width{};
    double height{};
  };

  /** @brief The value, unless it is older than `silence_`. */
  template <typename Value>
  [[nodiscard]] std::optional<Value> Fresh(const std::optional<Dated<Value>>& t_dated) const {
    if (t_dated && Clock::now() - t_dated->at <= silence_) {
      return t_dated->value;
    }
    return std::nullopt;
  }

  void OnJointCommand(const sensor_msgs::msg::JointState& t_message);
  void PublishJointStates();
  void PublishHud();

  ModelPose pose_;
  std::chrono::milliseconds silence_{};

  std::optional<Dated<bool>> armed_;
  std::optional<Dated<bool>> servo_ready_;
  std::optional<Dated<WalkReading>> walk_;
  std::optional<Dated<SticksReading>> sticks_;
  std::optional<Dated<PictureSize>> picture_;

  rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr joint_publisher_;
  rclcpp::Publisher<foxglove_msgs::msg::ImageAnnotations>::SharedPtr hud_publisher_;
  rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr command_subscriber_;
  rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr armed_subscriber_;
  rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr ready_subscriber_;
  rclcpp::Subscription<hexapod_msgs::msg::GaitState>::SharedPtr gait_subscriber_;
  rclcpp::Subscription<hexapod_msgs::msg::JoypadState>::SharedPtr joypad_subscriber_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_subscriber_;
  rclcpp::TimerBase::SharedPtr joint_timer_;
  rclcpp::TimerBase::SharedPtr hud_timer_;
};

}  // namespace hexapod::dashboard

#endif  // HEXAPOD_DASHBOARD_DASHBOARD_NODE_H_
