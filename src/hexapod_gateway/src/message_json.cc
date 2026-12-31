/**
 * @file message_json.cc
 * @brief The small messages of the robot as JSON, field by field.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/message_json.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <geometry_msgs/msg/vector3.hpp>
#include <rcl_interfaces/msg/log.hpp>
#include <string>
#include <string_view>
#include <utility>

namespace hexapod::gateway {

namespace {

// A float32 written as a double shows digits that mean nothing: 0.10000000149.
double Rounded(const double t_value) {
  constexpr double kSteps = 1000.0;
  return std::round(t_value * kSteps) / kSteps;
}

template <typename Numbers>
nlohmann::ordered_json RoundedList(const Numbers& t_values) {
  auto list = nlohmann::ordered_json::array();
  for (const auto value : t_values) {
    list.push_back(Rounded(value));
  }
  return list;
}

std::string_view NameOfLevel(const std::uint8_t t_level) {
  using rcl_interfaces::msg::Log;
  if (t_level >= Log::FATAL) {
    return "fatal";
  }
  if (t_level >= Log::ERROR) {
    return "error";
  }
  if (t_level >= Log::WARN) {
    return "warn";
  }
  return t_level >= Log::INFO ? "info" : "debug";
}

nlohmann::ordered_json AxesToJson(const geometry_msgs::msg::Vector3& t_axes) {
  return {{"x", Rounded(t_axes.x)}, {"y", Rounded(t_axes.y)}, {"z", Rounded(t_axes.z)}};
}

}  // namespace

nlohmann::ordered_json ToJson(const std_msgs::msg::String& t_message) { return {{"text", t_message.data}}; }

nlohmann::ordered_json ToJson(const hexapod_msgs::msg::DashboardStatus& t_message) {
  return {{"joint_command_age_s", Rounded(t_message.joint_command_age_s)},
          {"motion_enabled_age_s", Rounded(t_message.motion_enabled_age_s)},
          {"servo_ready_age_s", Rounded(t_message.servo_ready_age_s)},
          {"gait_state_age_s", Rounded(t_message.gait_state_age_s)},
          {"joypad_state_age_s", Rounded(t_message.joypad_state_age_s)},
          {"camera_age_s", Rounded(t_message.camera_age_s)},
          {"joint_command_rate_hz", Rounded(t_message.joint_command_rate_hz)},
          {"camera_rate_hz", Rounded(t_message.camera_rate_hz)},
          {"camera_width", t_message.camera_width},
          {"camera_height", t_message.camera_height}};
}

nlohmann::ordered_json ToJson(const std_msgs::msg::Bool& t_message) { return {{"enabled", t_message.data}}; }

nlohmann::ordered_json ToJson(const sensor_msgs::msg::JointState& t_message) {
  return {{"name", t_message.name}, {"position", RoundedList(t_message.position)}};
}

nlohmann::ordered_json ToJson(const hexapod_msgs::msg::GaitState& t_message) {
  return {{"gait", t_message.gait},
          {"selected", t_message.selected},
          {"speed", Rounded(t_message.speed)},
          // Not rounded: a client may send the ends of the range back, and they have to be in it.
          {"step_length", t_message.step_length},
          {"step_height", t_message.step_height},
          {"step_length_min", t_message.step_length_min},
          {"step_length_max", t_message.step_length_max},
          {"step_height_min", t_message.step_height_min},
          {"step_height_max", t_message.step_height_max},
          {"walking", t_message.walking},
          {"base_x", Rounded(t_message.base_x)},
          {"base_y", Rounded(t_message.base_y)},
          {"base_yaw", Rounded(t_message.base_yaw)},
          {"foot_x", RoundedList(t_message.foot_x)},
          {"foot_y", RoundedList(t_message.foot_y)},
          {"foot_z", RoundedList(t_message.foot_z)},
          {"body_x", Rounded(t_message.body_x)},
          {"body_y", Rounded(t_message.body_y)},
          {"body_z", Rounded(t_message.body_z)},
          {"body_roll", Rounded(t_message.body_roll)},
          {"body_pitch", Rounded(t_message.body_pitch)},
          {"body_yaw", Rounded(t_message.body_yaw)},
          {"tilt_from_joypad", t_message.tilt_from_joypad},
          {"frozen_by", t_message.frozen_by}};
}

nlohmann::ordered_json ToJson(const hexapod_msgs::msg::GaitSettings& t_message) {
  // Not rounded: a client sends them back.
  return {{"gait", t_message.gait},
          {"speed", t_message.speed},
          {"step_length", t_message.step_length},
          {"step_height", t_message.step_height}};
}

nlohmann::ordered_json ToJson(const nav_msgs::msg::Path& t_message) {
  auto x = nlohmann::ordered_json::array();
  auto y = nlohmann::ordered_json::array();
  for (const auto& kept : t_message.poses) {
    x.push_back(Rounded(kept.pose.position.x));
    y.push_back(Rounded(kept.pose.position.y));
  }
  return {{"x", std::move(x)}, {"y", std::move(y)}};
}

nlohmann::ordered_json ToJson(const hexapod_msgs::msg::DashboardObstacles& t_message) {
  return {{"image_width", t_message.image_width},
          {"image_height", t_message.image_height},
          {"x", t_message.x},
          {"y", t_message.y},
          {"width", t_message.width},
          {"height", t_message.height},
          {"distance_m", RoundedList(t_message.distance_m)}};
}

nlohmann::ordered_json ToJson(const hexapod_msgs::msg::ArmTicket& t_message) {
  return {{"ticket", std::to_string(t_message.ticket)}, {"valid_ms", t_message.valid_ms}};
}

nlohmann::ordered_json ToJson(const hexapod_msgs::msg::JoypadState& t_message) {
  return {{"left_x", Rounded(t_message.left_x)},
          {"left_y", Rounded(t_message.left_y)},
          {"right_x", Rounded(t_message.right_x)},
          {"right_y", Rounded(t_message.right_y)},
          {"l2", Rounded(t_message.l2)},
          {"r2", Rounded(t_message.r2)},
          {"cross", t_message.cross},
          {"circle", t_message.circle},
          {"triangle", t_message.triangle},
          {"square", t_message.square},
          {"l1", t_message.l1},
          {"r1", t_message.r1},
          {"select", t_message.select},
          {"start", t_message.start},
          {"playstation", t_message.playstation},
          {"l3", t_message.l3},
          {"r3", t_message.r3},
          {"up", t_message.up},
          {"down", t_message.down},
          {"left", t_message.left},
          {"right", t_message.right},
          {"tilt_known", t_message.tilt_known},
          {"tilt_roll", Rounded(t_message.tilt_roll)},
          {"tilt_pitch", Rounded(t_message.tilt_pitch)}};
}

nlohmann::ordered_json ToJson(const hexapod_msgs::msg::DashboardLog& t_message) {
  constexpr std::int64_t kMillisecondsInSecond{1000};
  constexpr std::int64_t kNanosecondsInMillisecond{1'000'000};
  auto lines = nlohmann::ordered_json::array();
  const std::size_t count =
      std::min({t_message.stamp.size(), t_message.level.size(), t_message.source.size(), t_message.text.size()});
  for (std::size_t i = 0; i < count; ++i) {
    const auto& stamp = t_message.stamp[i];
    lines.push_back({{"t_ms", (stamp.sec * kMillisecondsInSecond) + (stamp.nanosec / kNanosecondsInMillisecond)},
                     {"level", NameOfLevel(t_message.level[i])},
                     {"source", t_message.source[i]},
                     {"text", t_message.text[i]}});
  }
  return {{"run", t_message.run},
          {"file", t_message.file},
          {"problem", t_message.problem},
          {"first", t_message.first},
          {"lines", std::move(lines)}};
}

nlohmann::ordered_json GyroToJson(const sensor_msgs::msg::Imu& t_message) {
  return AxesToJson(t_message.angular_velocity);
}

nlohmann::ordered_json AccelToJson(const sensor_msgs::msg::Imu& t_message) {
  return AxesToJson(t_message.linear_acceleration);
}

}  // namespace hexapod::gateway
