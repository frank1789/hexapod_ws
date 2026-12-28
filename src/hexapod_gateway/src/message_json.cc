/**
 * @file message_json.cc
 * @brief The small messages of the robot as JSON, field by field.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/message_json.h"

#include <cmath>

namespace hexapod::gateway {

namespace {

// A float32 written as a double shows digits that mean nothing: 0.10000000149.
double Rounded(const float t_value) {
  constexpr double kSteps = 1000.0;
  return std::round(static_cast<double>(t_value) * kSteps) / kSteps;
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

}  // namespace hexapod::gateway
