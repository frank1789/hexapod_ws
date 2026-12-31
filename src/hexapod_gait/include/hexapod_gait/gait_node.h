/**
 * @file gait_node.h
 * @brief Walks with the joypad and publishes the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_GAIT_NODE_H_
#define HEXAPOD_GAIT_GAIT_NODE_H_

#include <chrono>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <string>

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/body_walk.h"
#include "hexapod_gait/gait_engine.h"
#include "hexapod_gait/joypad_drive.h"
#include "hexapod_gait/tilt_mode.h"
#include "hexapod_msgs/msg/gait_settings.hpp"
#include "hexapod_msgs/msg/gait_state.hpp"
#include "hexapod_msgs/msg/joypad_state.hpp"
#include "std_msgs/msg/bool.hpp"
#include "std_msgs/msg/string.hpp"

namespace hexapod::gait {

/**
 * @brief The walking cycle as a node.
 *
 * ```
 * joypad/state, gait/settings, motion_enabled, pose_source -> gait/state
 *                                                             gait/defaults
 * ```
 *
 * `gait/defaults` holds what the walk began with, from the configuration: whoever sends it back on
 * `gait/settings` undoes every change since, by the way of any other change.
 *
 * It says where the feet and the body go and moves no joint: nothing here reaches the
 * servos. L3 pressed in goes to the next gait, Triangle brings the walk and the body to rest.
 * Select makes the body follow the tilt of the joypad, or no longer: @ref TiltMode. `motion_enabled` and
 * `pose_source` are read for that alone, because it is on only while the armed robot follows the walk; whether the
 * robot may move is not decided here. A bridge that is silent counts as neither.
 *
 * What it says always has a pose in `hexapod_model`: a walk that comes to a place out of reach freezes and
 * goes on being published as it stands, with the leg in `frozen_by`. The rules are those of @ref BodyWalk.
 */
class GaitNode : public rclcpp::Node {
 public:
  /**
   * @throws std::invalid_argument if a parameter is out of range
   * @throws std::runtime_error if the lengths of the legs cannot be read
   */
  explicit GaitNode(const rclcpp::NodeOptions& t_options = rclcpp::NodeOptions());

 private:
  using Clock = std::chrono::steady_clock;

  [[nodiscard]] WalkSettings ReadWalkSettings();
  [[nodiscard]] BodyMoves ReadBodyMoves();
  [[nodiscard]] hexapod_msgs::msg::GaitSettings SettingsInUse() const;
  void OnJoypad(const hexapod_msgs::msg::JoypadState& t_message);
  void OnSettings(const hexapod_msgs::msg::GaitSettings& t_message);
  void Select(std::size_t t_gait);
  void Tick();
  [[nodiscard]] BridgeSays HeardFromTheBridge(Clock::time_point t_now) const;
  void CheckTheBridge(Clock::time_point t_now);
  void TellTheTilt();
  void Publish();

  WalkSettings settings_;
  BodyWalk walk_;
  JoypadDrive joypad_;
  PressDetector next_gait_;
  RestReturn rest_;
  TiltMode tilt_;
  Drive wanted_{};
  BodyDrive body_wanted_{};
  std::optional<Clock::time_point> last_joypad_;
  /** @brief Something the bridge said, and when. */
  struct Said {
    bool is_so{false};
    Clock::time_point at;
  };
  std::optional<Said> armed_;
  std::optional<Said> follows_the_walk_;
  Clock::time_point last_tick_{Clock::now()};
  std::chrono::milliseconds joypad_timeout_{};
  hexapod_msgs::msg::GaitSettings defaults_;

  rclcpp::Publisher<hexapod_msgs::msg::GaitState>::SharedPtr state_publisher_;
  rclcpp::Publisher<hexapod_msgs::msg::GaitSettings>::SharedPtr defaults_publisher_;
  rclcpp::Subscription<hexapod_msgs::msg::JoypadState>::SharedPtr joypad_subscriber_;
  rclcpp::Subscription<hexapod_msgs::msg::GaitSettings>::SharedPtr settings_subscriber_;
  rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr motion_subscriber_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr source_subscriber_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::TimerBase::SharedPtr defaults_timer_;
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_GAIT_NODE_H_
