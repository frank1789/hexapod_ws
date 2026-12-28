/**
 * @file gateway_node.h
 * @brief Hears the topics of the dashboard and hands them to the server.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_GATEWAY_NODE_H_
#define HEXAPOD_GATEWAY_GATEWAY_NODE_H_

#include <chrono>
#include <hexapod_msgs/msg/dashboard_status.hpp>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/compressed_image.hpp>
#include <std_msgs/msg/string.hpp>
#include <string>

#include "hexapod_gateway/server.h"

namespace hexapod::gateway {

/**
 * @brief Read-only by construction: subscriptions, and nothing else.
 *
 * The node has no publisher, no service and no client, not even those rclcpp gives every
 * node: /rosout, /parameter_events and the parameter services are switched off. A
 * viewer therefore has no way to the robot through here, and test_gateway_node fails when
 * the ROS graph shows one.
 *
 * The picture is subscribed to only while a client is connected: the previews make it only
 * while somebody reads it, and the camera sends nothing for it otherwise.
 */
class GatewayNode : public rclcpp::Node {
 public:
  /**
   * @throws std::invalid_argument on a parameter out of its range
   * @throws std::runtime_error when the port cannot be had
   */
  explicit GatewayNode(const rclcpp::NodeOptions& t_options = rclcpp::NodeOptions());

  /** @brief The port the server listens on. */
  [[nodiscard]] int port() const { return server_->port(); }

 private:
  void OnTimer();
  void OnPicture(const sensor_msgs::msg::CompressedImage& t_message);
  void LogTraffic();

  std::string color_topic_;
  std::unique_ptr<Server> server_;
  ServerStats logged_;
  std::chrono::steady_clock::time_point log_due_;

  rclcpp::Subscription<sensor_msgs::msg::CompressedImage>::SharedPtr color_subscriber_;
  rclcpp::Subscription<std_msgs::msg::String>::SharedPtr hud_subscriber_;
  rclcpp::Subscription<hexapod_msgs::msg::DashboardStatus>::SharedPtr status_subscriber_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::TimerBase::SharedPtr alive_timer_;
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_GATEWAY_NODE_H_
