/**
 * @file dashboard_node.h
 * @brief Gives a viewer what the robot does not publish by itself.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_DASHBOARD_DASHBOARD_NODE_H_
#define HEXAPOD_DASHBOARD_DASHBOARD_NODE_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <string>

#include "hexapod_dashboard/footholds.h"
#include "hexapod_dashboard/hud.h"
#include "hexapod_dashboard/rate_meter.h"
#include "hexapod_dashboard/track.h"
#include "hexapod_model/model_pose.h"
#include "hexapod_msgs/msg/dashboard_status.hpp"
#include "hexapod_msgs/msg/gait_state.hpp"
#include "hexapod_msgs/msg/joypad_state.hpp"
#include "nav_msgs/msg/path.hpp"
#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/joint_state.hpp"
#include "std_msgs/msg/bool.hpp"
#include "std_msgs/msg/string.hpp"
#include "tf2_ros/transform_broadcaster.h"
#include "visualization_msgs/msg/marker_array.hpp"

namespace hexapod::dashboard {

/**
 * @brief The robot, made readable for a viewer.
 *
 * ```
 * joint_command                                  -> joint_states             radians of the URDF
 *                                                -> dashboard/joint_degrees  degrees as commanded
 * motion_enabled, pose_source, servo_ready, gait/state,
 * joypad/state, the camera_info of the camera    -> dashboard/hud            lines of text
 * all of the above but pose_source               -> dashboard/status         ages and rates
 * gait/state                                     -> /tf                      gait_odom -> gait_base
 *                                                -> dashboard/track          the way walked
 *                                                -> dashboard/footholds      the six feet
 * ```
 *
 * It only listens: nothing it publishes is read by the bridge, the walk or the
 * servos. `joint_states` and `dashboard/joint_degrees` are the pose that was
 * asked for, not one that was measured: the servos report nothing.
 *
 * `dashboard/status` says how old the view of this node is, not how slow the
 * network is: nothing here measures a latency.
 *
 * The track and the feet are what the walk counted from its steps, neither a
 * plan nor a measurement: a robot that slips is somewhere else. Their frames,
 * `gait_odom` and `gait_base`, are joined to no frame of the URDF on purpose:
 * how the axes of the walk sit on the model is not settled, so the walk has a
 * tree of its own. While `gait/state` is silent nothing of the walk is
 * published, and the feet are deleted from the viewer once.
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
    std::uint32_t width{};
    std::uint32_t height{};
  };

  /** @brief What one `gait/state` gives the 3D view. */
  struct WalkView {
    BasePose base;
    std::array<Foothold, kLegCount> feet;
  };

  /** @brief The value, unless it is older than `silence_`. */
  template <typename Value>
  [[nodiscard]] std::optional<Value> Fresh(const std::optional<Dated<Value>>& t_dated) const {
    if (t_dated && Clock::now() - t_dated->at <= silence_) {
      return t_dated->value;
    }
    return std::nullopt;
  }

  /** @brief Seconds since a moment, or -1 for a topic that was never heard. */
  [[nodiscard]] static float Age(const std::optional<Clock::time_point>& t_heard, Clock::time_point t_now);

  template <typename Value>
  [[nodiscard]] static std::optional<Clock::time_point> Heard(const std::optional<Dated<Value>>& t_dated) {
    return t_dated ? std::optional{t_dated->at} : std::nullopt;
  }

  void Subscribe(const std::string& t_camera_info_topic);
  void OnJointCommand(const sensor_msgs::msg::JointState& t_message);
  void OnGaitState(const hexapod_msgs::msg::GaitState& t_message);
  void OnCameraInfo(const sensor_msgs::msg::CameraInfo& t_message);
  void PublishJointStates();
  void PublishHud();
  void PublishStatus();
  void PublishWalk();

  model::ModelPose pose_;
  Track track_;
  RateMeter command_rate_;
  RateMeter camera_rate_;
  std::chrono::milliseconds silence_{};
  double foot_ground_tolerance_m_{};
  /** @brief Whether the viewer was sent feet that it has not been told to delete. */
  bool footholds_shown_{false};

  std::optional<Clock::time_point> command_heard_;
  std::optional<Clock::time_point> camera_heard_;
  std::optional<Dated<WalkView>> walk_view_;

  std::optional<Dated<bool>> armed_;
  std::optional<Dated<std::string>> pose_source_;
  std::optional<Dated<bool>> servo_ready_;
  std::optional<Dated<WalkReading>> walk_;
  std::optional<Dated<SticksReading>> sticks_;
  std::optional<Dated<PictureSize>> picture_;

  rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr joint_publisher_;
  rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr degrees_publisher_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr hud_publisher_;
  rclcpp::Publisher<hexapod_msgs::msg::DashboardStatus>::SharedPtr status_publisher_;
  rclcpp::Publisher<nav_msgs::msg::Path>::SharedPtr track_publisher_;
  rclcpp::Publisher<visualization_msgs::msg::MarkerArray>::SharedPtr footholds_publisher_;
  std::unique_ptr<tf2_ros::TransformBroadcaster> walk_broadcaster_;
  rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr command_subscriber_;
  rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr armed_subscriber_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr source_subscriber_;
  rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr ready_subscriber_;
  rclcpp::Subscription<hexapod_msgs::msg::GaitState>::SharedPtr gait_subscriber_;
  rclcpp::Subscription<hexapod_msgs::msg::JoypadState>::SharedPtr joypad_subscriber_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_subscriber_;
  rclcpp::TimerBase::SharedPtr joint_timer_;
  rclcpp::TimerBase::SharedPtr hud_timer_;
};

}  // namespace hexapod::dashboard

#endif  // HEXAPOD_DASHBOARD_DASHBOARD_NODE_H_
