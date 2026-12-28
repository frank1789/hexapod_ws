/**
 * @file command_relay.h
 * @brief Carries the orders of the clients to the nodes that decide about them.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_COMMAND_RELAY_H_
#define HEXAPOD_GATEWAY_COMMAND_RELAY_H_

#include <chrono>
#include <hexapod_msgs/msg/gait_settings.hpp>
#include <memory>
#include <mutex>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int32.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <string>
#include <vector>

#include "hexapod_gateway/command.h"
#include "hexapod_gateway/server.h"

namespace hexapod::gateway {

/**
 * @brief The whole of what a client can reach on the ROS graph.
 *
 * | Order | Goes to |
 * |---|---|
 * | `Stop`, `Arm` | the services `/hexapod_bridge/stop` and `/hexapod_bridge/arm` |
 * | `GaitChange` | the topic `/gait/settings`, which `hexapod_gait` reads |
 * | `ServoSpeed` | the topic `/write_interval`, which the servo node limits |
 *
 * The names are fixed here and are no parameters. It decides nothing about the robot:
 * MotionGate in the bridge says whether it may move, and asks the same of the joypad.
 *
 * **A stop wins over every arm that was asked for before it.** The two are services of their
 * own, so the middleware promises nothing about their order. An arm that is still on its way
 * when a stop comes is therefore undone with a second stop as soon as it is confirmed, however
 * late that is, and none is sent while a stop is on its way.
 */
class CommandRelay {
 public:
  /** @param t_answer_limit how long the bridge has to confirm an arm or a stop */
  CommandRelay(rclcpp::Node* t_node, std::chrono::milliseconds t_answer_limit);

  /** @brief Send an order on its way. Never waits; from any thread. */
  void Act(const Order& t_order, const std::string& t_peer, Reply t_reply);

 private:
  using Clock = std::chrono::steady_clock;
  using Trigger = std_srvs::srv::Trigger;

  /** @brief One call of a service of the bridge, and who waits for how it ends. */
  struct Call {
    Clock::time_point deadline;
    std::vector<Reply> waiting;
    bool undo{}; /**< Of an arm: nobody wants it any more. */
  };

  // All of these are called with the mutex held.
  void AskToStop(Reply t_reply);
  void SendStop(std::vector<Reply> t_waiting);
  void AskToArm(Reply t_reply);
  void Send(const GaitChange& t_change, const Reply& t_reply);
  void Send(const ServoSpeed& t_speed, const Reply& t_reply);

  void OnStopAnswer(const std::shared_ptr<Call>& t_call, const Trigger::Response& t_response);
  void OnArmAnswer(const std::shared_ptr<Call>& t_call, const Trigger::Response& t_response);
  void EndStop();
  void OnTimer();

  rclcpp::Logger logger_;
  std::chrono::milliseconds answer_limit_;

  std::mutex mutex_;
  std::shared_ptr<Call> stop_;         /**< On its way, or null. */
  std::vector<Reply> wants_stop_next_; /**< Asked while that one was on its way. */
  std::shared_ptr<Call> arm_;          /**< On its way and still wanted, or null. */

  rclcpp::Client<Trigger>::SharedPtr stop_client_;
  rclcpp::Client<Trigger>::SharedPtr arm_client_;
  rclcpp::Publisher<hexapod_msgs::msg::GaitSettings>::SharedPtr gait_publisher_;
  rclcpp::Publisher<std_msgs::msg::UInt32>::SharedPtr interval_publisher_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_COMMAND_RELAY_H_
