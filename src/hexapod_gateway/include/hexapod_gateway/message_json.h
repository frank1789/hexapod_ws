/**
 * @file message_json.h
 * @brief The small messages of the robot as JSON, field by field.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_MESSAGE_JSON_H_
#define HEXAPOD_GATEWAY_MESSAGE_JSON_H_

#include <hexapod_msgs/msg/arm_ticket.hpp>
#include <hexapod_msgs/msg/dashboard_log.hpp>
#include <hexapod_msgs/msg/dashboard_obstacles.hpp>
#include <hexapod_msgs/msg/dashboard_status.hpp>
#include <hexapod_msgs/msg/gait_settings.hpp>
#include <hexapod_msgs/msg/gait_state.hpp>
#include <hexapod_msgs/msg/joypad_state.hpp>
#include <nav_msgs/msg/path.hpp>
#include <nlohmann/json.hpp>
#include <sensor_msgs/msg/imu.hpp>
#include <sensor_msgs/msg/joint_state.hpp>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/string.hpp>

namespace hexapod::gateway {

// Fields keep the names of the message unless it says otherwise. Numbers with a fraction are
// rounded to a thousandth.

/** @brief `dashboard/hud` and `pose_source`: `{"text": ...}`. */
[[nodiscard]] nlohmann::ordered_json ToJson(const std_msgs::msg::String& t_message);

/** @brief `dashboard/status`. */
[[nodiscard]] nlohmann::ordered_json ToJson(const hexapod_msgs::msg::DashboardStatus& t_message);

/** @brief `motion_enabled`: `{"enabled": ...}`. */
[[nodiscard]] nlohmann::ordered_json ToJson(const std_msgs::msg::Bool& t_message);

/** @brief `dashboard/joint_degrees`: `name` and `position`; velocity and effort are always empty. */
[[nodiscard]] nlohmann::ordered_json ToJson(const sensor_msgs::msg::JointState& t_message);

/** @brief `gait/state`. */
[[nodiscard]] nlohmann::ordered_json ToJson(const hexapod_msgs::msg::GaitState& t_message);

/** @brief `gait/defaults`: what the walk began with. */
[[nodiscard]] nlohmann::ordered_json ToJson(const hexapod_msgs::msg::GaitSettings& t_message);

/** @brief `dashboard/track`: the positions of the poses, as the lists `x` and `y`. */
[[nodiscard]] nlohmann::ordered_json ToJson(const nav_msgs::msg::Path& t_message);

/** @brief `dashboard/obstacles`, without its stamp. */
[[nodiscard]] nlohmann::ordered_json ToJson(const hexapod_msgs::msg::DashboardObstacles& t_message);

/** @brief `hexapod_bridge/arm_ticket`: the ticket as text, because a client may read numbers as doubles. */
[[nodiscard]] nlohmann::ordered_json ToJson(const hexapod_msgs::msg::ArmTicket& t_message);

/** @brief `joypad/state`: what a person does with the joypad of the robot. */
[[nodiscard]] nlohmann::ordered_json ToJson(const hexapod_msgs::msg::JoypadState& t_message);

/** @brief `dashboard/log`: its lists as one list `lines`, each with `t_ms`, `level`, `source`, `text`. */
[[nodiscard]] nlohmann::ordered_json ToJson(const hexapod_msgs::msg::DashboardLog& t_message);

/** @brief The gyroscope of the camera: `x`, `y`, `z` of the angular velocity, in rad/s. */
[[nodiscard]] nlohmann::ordered_json GyroToJson(const sensor_msgs::msg::Imu& t_message);

/** @brief The accelerometer of the camera: `x`, `y`, `z` in m/s². */
[[nodiscard]] nlohmann::ordered_json AccelToJson(const sensor_msgs::msg::Imu& t_message);

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_MESSAGE_JSON_H_
