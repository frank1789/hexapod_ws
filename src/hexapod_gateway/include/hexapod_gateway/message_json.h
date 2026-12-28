/**
 * @file message_json.h
 * @brief The small messages of the robot as JSON, field by field.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_MESSAGE_JSON_H_
#define HEXAPOD_GATEWAY_MESSAGE_JSON_H_

#include <hexapod_msgs/msg/dashboard_status.hpp>
#include <nlohmann/json.hpp>
#include <std_msgs/msg/string.hpp>

namespace hexapod::gateway {

/** @brief `dashboard/hud`: `{"text": ...}`. */
[[nodiscard]] nlohmann::ordered_json ToJson(const std_msgs::msg::String& t_message);

/** @brief `dashboard/status`: its fields under their own names, ages and rates to a thousandth. */
[[nodiscard]] nlohmann::ordered_json ToJson(const hexapod_msgs::msg::DashboardStatus& t_message);

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_MESSAGE_JSON_H_
