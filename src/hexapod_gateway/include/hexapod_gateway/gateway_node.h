/**
 * @file gateway_node.h
 * @brief Hears the topics of the dashboard and hands them to the server.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_GATEWAY_NODE_H_
#define HEXAPOD_GATEWAY_GATEWAY_NODE_H_

#include <chrono>
#include <cstddef>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/compressed_image.hpp>
#include <vector>

#include "hexapod_gateway/server.h"
#include "hexapod_gateway/wire.h"

namespace hexapod::gateway {

/**
 * @brief Read-only by construction: subscriptions, and nothing else.
 *
 * The node has no publisher, no service and no client, not even those rclcpp gives every
 * node: /rosout, /parameter_events and the parameter services are switched off. A
 * viewer therefore has no way to the robot through here, and test_gateway_node fails when
 * the ROS graph shows one.
 *
 * Every topic is subscribed to only while a client is connected: the previews make the
 * picture and look for obstacles only while somebody reads them, and the camera sends nothing
 * for them otherwise.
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
  /** @brief Subscribe to everything the hello announces. */
  void Watch();

  /** @brief Subscribe to one topic and pass it on as text, so many times a second at most. */
  template <typename Message>
  void Carry(std::size_t t_feed, nlohmann::ordered_json (*t_to_json)(const Message&),
             std::optional<double> t_rate_hz = std::nullopt);

  void OnTimer();
  void OnPicture(const sensor_msgs::msg::CompressedImage& t_message);
  void LogTraffic();

  std::vector<Feed> feeds_;
  double feed_rate_hz_;
  double track_rate_hz_;
  std::unique_ptr<Server> server_;
  ServerStats logged_;
  std::chrono::steady_clock::time_point log_due_;

  std::vector<rclcpp::SubscriptionBase::SharedPtr> subscriptions_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::TimerBase::SharedPtr alive_timer_;
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_GATEWAY_NODE_H_
