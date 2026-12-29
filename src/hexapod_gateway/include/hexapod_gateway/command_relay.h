/**
 * @file command_relay.h
 * @brief Carries the orders of the clients to the nodes that decide about them.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_COMMAND_RELAY_H_
#define HEXAPOD_GATEWAY_COMMAND_RELAY_H_

#include <chrono>
#include <cstdint>
#include <hexapod_msgs/msg/arm_ticket.hpp>
#include <hexapod_msgs/msg/gait_settings.hpp>
#include <hexapod_msgs/msg/gait_state.hpp>
#include <hexapod_msgs/srv/arm_with_ticket.hpp>
#include <memory>
#include <mutex>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int32.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_gait/step_limits.h"
#include "hexapod_gateway/command.h"
#include "hexapod_gateway/server.h"

namespace hexapod::gateway {

/**
 * @brief The whole of what a client can reach on the ROS graph.
 *
 * | Order | Goes to |
 * |---|---|
 * | `Stop` | the service `/hexapod_bridge/stop` |
 * | `Arm` | the service `/hexapod_bridge/arm_with_ticket` |
 * | `GaitChange` | the topic `/gait/settings`, which `hexapod_gait` reads |
 * | `ServoSpeed` | the topic `/write_interval`, which the servo node limits |
 *
 * The names are fixed here and are no parameters. It decides nothing about the robot:
 * MotionGate in the bridge says whether it may move, and asks the same of the joypad.
 *
 * `/gait/settings` is a topic, so nobody answers what is sent there. Which steps the robot
 * takes is known from its own words alone, in `/gait/state`, so that the client is told when
 * its step is not one of them. `hexapod_gait` checks it again.
 *
 * **A stop goes out at once, from the thread that read it**, whether or not an earlier one
 * was answered and whether or not the ROS executor still turns. It needs nothing but the
 * middleware.
 *
 * **A stop wins over every arm that was asked for before it, and the bridge sees to that.**
 * An arm carries the ticket its client held when the button was pressed, one of those the
 * gateway hands on as the feed `arm_ticket`. The bridge replaces it at every stop, whoever
 * asked for it, and lets it expire, so an arm that was held up anywhere on the way is refused
 * there. **No other ticket is ever put in its place**, nothing is sent twice, and nothing has to
 * be undone here.
 */
class CommandRelay {
 public:
  /** @brief Where the bridge hands out what an arm has to carry. */
  static constexpr const char* kTicketTopic = "/hexapod_bridge/arm_ticket";

  /** @param t_answer_limit how long the bridge has to confirm an arm or a stop */
  CommandRelay(rclcpp::Node* t_node, std::chrono::milliseconds t_answer_limit);

  /** @brief Send an order on its way. Never waits for the robot; from any thread. */
  void Act(const Order& t_order, const std::string& t_peer, Reply t_reply);

  /** @brief Hear from the walk which steps it takes. */
  void OnGait(const hexapod_msgs::msg::GaitState& t_message);

  /** @brief Nobody listens to the walk any more: what it said last is not to be relied on. */
  void ForgetGait();

 private:
  using Clock = std::chrono::steady_clock;
  using ArmWithTicket = hexapod_msgs::srv::ArmWithTicket;
  using Trigger = std_srvs::srv::Trigger;

  /** @brief One call of a service of the bridge, and who waits for how it ends. */
  struct Call {
    std::string peer;
    Clock::time_point deadline;
    Reply waiting;          /**< Empty once it was told. */
    std::int64_t request{}; /**< By which its client knows it. */
  };
  using Calls = std::vector<std::shared_ptr<Call>>;

  // Without the mutex, so that a stop waits for nothing.
  void SendStop(const std::string& t_peer, Reply t_reply);

  // All of these are called with the mutex held.
  void SendArm(const Arm& t_arm, const std::string& t_peer, Reply t_reply);
  void Send(const GaitChange& t_change, const Reply& t_reply);
  void Send(const ServoSpeed& t_speed, const Reply& t_reply);
  void AbandonArms(Refusal t_refusal, std::string_view t_detail);
  void GiveUpWhatIsLate();

  void OnStopAnswer(const std::shared_ptr<Call>& t_call, const Trigger::Response& t_response);
  void OnArmAnswer(const std::shared_ptr<Call>& t_call, const ArmWithTicket::Response& t_response);
  void OnTicket(const hexapod_msgs::msg::ArmTicket& t_message);

  rclcpp::Logger logger_;
  std::chrono::milliseconds answer_limit_;

  std::mutex mutex_;
  Calls stops_;                           /**< Sent, and no word yet; the oldest first. */
  Calls arms_;                            /**< On their way and still wanted; the oldest first. */
  std::chrono::milliseconds ticket_life_; /**< The most one is worth, as the bridge said last. */
  std::optional<gait::StepLimits> steps_; /**< As the walk said last; none before, and no copy of it here. */

  rclcpp::Client<Trigger>::SharedPtr stop_client_;
  rclcpp::Client<ArmWithTicket>::SharedPtr arm_client_;
  rclcpp::Publisher<hexapod_msgs::msg::GaitSettings>::SharedPtr gait_publisher_;
  rclcpp::Publisher<std_msgs::msg::UInt32>::SharedPtr interval_publisher_;
  rclcpp::Subscription<hexapod_msgs::msg::ArmTicket>::SharedPtr ticket_subscriber_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_COMMAND_RELAY_H_
