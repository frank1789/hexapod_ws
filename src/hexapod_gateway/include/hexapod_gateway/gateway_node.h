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
#include <functional>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/compressed_image.hpp>
#include <vector>

#include "hexapod_gateway/command_relay.h"
#include "hexapod_gateway/points_file.h"
#include "hexapod_gateway/server.h"
#include "hexapod_gateway/wire.h"

namespace hexapod::gateway {

/**
 * @brief Subscriptions, and the few ways to the robot that CommandRelay holds.
 *
 * **Nothing a client sends can reach `joint_command`, and the node offers the graph nothing
 * beyond the endpoints of CommandRelay.** Not even what rclcpp gives every node: /rosout,
 * /parameter_events and the parameter services are switched off. test_gateway_node asks the
 * graph for the exact list and fails when it is another one.
 *
 * With `allow_commands` false there is no CommandRelay, and the node has subscriptions alone.
 *
 * Every topic is subscribed to only while a client is connected: the previews make the
 * picture and look for obstacles only while somebody reads them, and the camera sends nothing
 * for them otherwise. The optional ones, the layers of the viewer, are subscribed to only while
 * a client asks for them with `watch`.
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
  /** @brief Subscribe to everything the hello announces, but for what is optional. */
  void Watch();

  /**
   * @brief Subscribe to one topic and pass it on as text, so many times a second at most.
   *
   * `t_heard` gets every message, whatever the rate.
   */
  template <typename Message>
  void Carry(std::size_t t_feed, nlohmann::ordered_json (*t_to_json)(const Message&),
             std::optional<double> t_rate_hz = std::nullopt, std::function<void(const Message&)> t_heard = nullptr);

  /** @brief End every subscription, and with it what was learnt from one. */
  void Unwatch();

  /** @brief What the server may let clients ask for; nothing when `allow_commands` is false. */
  [[nodiscard]] std::optional<CommandRules> Commands();

  void OnTimer();
  [[nodiscard]] rclcpp::SubscriptionBase::SharedPtr SubscribeToPicture(std::size_t t_feed);
  void OnPicture(std::size_t t_feed, const sensor_msgs::msg::CompressedImage& t_message);
  void LogTraffic();

  /** @brief Read the point cloud again if its file is another one, and say what became of it. */
  void LookAtPoints();

  std::vector<Feed> feeds_;
  double feed_rate_hz_;
  double track_rate_hz_;
  // Before the server, whose thread calls both: they have to be there first and go last.
  std::unique_ptr<CommandRelay> relay_;
  std::shared_ptr<PointsFile> points_;  // null when no file was named
  std::unique_ptr<Server> server_;
  ServerStats logged_;
  std::chrono::steady_clock::time_point log_due_;

  std::vector<rclcpp::SubscriptionBase::SharedPtr> subscriptions_;
  // Of the optional feeds, by their number: here only while a client asks for one.
  std::map<std::size_t, rclcpp::SubscriptionBase::SharedPtr> optional_subscriptions_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::TimerBase::SharedPtr alive_timer_;
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_GATEWAY_NODE_H_
