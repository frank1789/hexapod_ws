/**
 * @file command_relay.cc
 * @brief Carries the orders of the clients to the nodes that decide about them.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/command_relay.h"

#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace hexapod::gateway {

namespace {

// rclcpp takes no other type of callback.
using Callback = rclcpp::Client<std_srvs::srv::Trigger>::CallbackType;
using Future = rclcpp::Client<std_srvs::srv::Trigger>::SharedFuture;

constexpr const char* kStopService = "/hexapod_bridge/stop";
constexpr const char* kArmService = "/hexapod_bridge/arm";
constexpr const char* kGaitTopic = "/gait/settings";
constexpr const char* kIntervalTopic = "/write_interval";

// As the bridge publishes them; the servo node reads its topic as transient local only.
constexpr int kGaitDepth = 10;

// How closely the limit of an answer is kept.
constexpr auto kTimerPeriod = std::chrono::milliseconds(50);

constexpr std::string_view kNoBridge = "no hexapod_bridge on the ROS graph";
constexpr std::string_view kStopFirst = "a stop came first, arm again to move";

void Tell(const std::vector<Reply>& t_waiting, const std::optional<Refusal> t_refusal,
          const std::string_view t_detail = {}) {
  for (const Reply& reply : t_waiting) {
    reply(t_refusal, t_detail);
  }
}

template <typename... Handlers>
struct Match : Handlers... {
  using Handlers::operator()...;
};

}  // namespace

CommandRelay::CommandRelay(rclcpp::Node* t_node, const std::chrono::milliseconds t_answer_limit)
    : logger_(t_node->get_logger()),
      answer_limit_(t_answer_limit),
      stop_client_(t_node->create_client<Trigger>(kStopService)),
      arm_client_(t_node->create_client<Trigger>(kArmService)),
      gait_publisher_(t_node->create_publisher<hexapod_msgs::msg::GaitSettings>(kGaitTopic, rclcpp::QoS(kGaitDepth))),
      interval_publisher_(
          t_node->create_publisher<std_msgs::msg::UInt32>(kIntervalTopic, rclcpp::QoS(1).transient_local())),
      timer_(t_node->create_wall_timer(kTimerPeriod, [this] { OnTimer(); })) {}

void CommandRelay::Act(const Order& t_order, const std::string& t_peer, Reply t_reply) {
  const std::scoped_lock lock(mutex_);
  // Nobody is asked who they are, so the log at least says where it came from.
  const auto log = [this, &t_peer](const std::string& t_what) {
    RCLCPP_WARN(logger_, "%s asks for: %s", t_peer.c_str(), t_what.c_str());
  };
  std::visit(Match{[&](const Stop&) {
                     // Many at once make one line and one call: stops are not limited in number.
                     if (!stop_) {
                       log("stop");
                     }
                     AskToStop(std::move(t_reply));
                   },
                   [&](const Arm&) {
                     log("arm");
                     AskToArm(std::move(t_reply));
                   },
                   [&](const GaitChange& t_change) {
                     log("gait '" + t_change.gait + "', speed " + std::to_string(t_change.speed));
                     Send(t_change, t_reply);
                   },
                   [&](const ServoSpeed& t_speed) {
                     log("one servo every " + std::to_string(t_speed.interval_ms) + " ms");
                     Send(t_speed, t_reply);
                   }},
             t_order);
}

void CommandRelay::AskToStop(Reply t_reply) {
  if (arm_) {
    arm_->undo = true;
    Tell(arm_->waiting, Refusal::kStopped, kStopFirst);
    arm_->waiting.clear();
    arm_.reset();
  }
  if (stop_) {
    // The one on its way may have passed the bridge before the joypad armed again.
    wants_stop_next_.push_back(std::move(t_reply));
    return;
  }
  SendStop({std::move(t_reply)});
}

void CommandRelay::SendStop(std::vector<Reply> t_waiting) {
  if (!stop_client_->service_is_ready()) {
    // Sent all the same: the graph may know less than there is. But nobody waits for it.
    stop_client_->async_send_request(std::make_shared<Trigger::Request>());
    stop_client_->prune_pending_requests();
    Tell(t_waiting, Refusal::kRobotUnreachable, kNoBridge);
    return;
  }
  stop_ = std::make_shared<Call>(Call{.deadline = Clock::now() + answer_limit_, .waiting = std::move(t_waiting)});
  stop_client_->async_send_request(
      std::make_shared<Trigger::Request>(),
      Callback([this, call = stop_](const Future& t_future) { OnStopAnswer(call, *t_future.get()); }));
}

void CommandRelay::OnStopAnswer(const std::shared_ptr<Call>& t_call, const Trigger::Response& t_response) {
  const std::scoped_lock lock(mutex_);
  Tell(t_call->waiting, t_response.success ? std::nullopt : std::optional(Refusal::kRobotRefused), t_response.message);
  t_call->waiting.clear();
  if (stop_ == t_call) {
    EndStop();
  }
}

void CommandRelay::EndStop() {
  stop_.reset();
  if (!wants_stop_next_.empty()) {
    SendStop(std::exchange(wants_stop_next_, {}));
  }
}

void CommandRelay::AskToArm(Reply t_reply) {
  if (stop_) {
    t_reply(Refusal::kStopped, kStopFirst);
    return;
  }
  if (arm_) {
    arm_->waiting.push_back(std::move(t_reply));
    return;
  }
  if (!arm_client_->service_is_ready()) {
    t_reply(Refusal::kRobotUnreachable, kNoBridge);
    return;
  }
  arm_ = std::make_shared<Call>(Call{.deadline = Clock::now() + answer_limit_, .waiting = {std::move(t_reply)}});
  arm_client_->async_send_request(
      std::make_shared<Trigger::Request>(),
      Callback([this, call = arm_](const Future& t_future) { OnArmAnswer(call, *t_future.get()); }));
}

void CommandRelay::OnArmAnswer(const std::shared_ptr<Call>& t_call, const Trigger::Response& t_response) {
  const std::scoped_lock lock(mutex_);
  if (arm_ == t_call) {
    arm_.reset();
  }
  if (t_response.success && t_call->undo) {
    RCLCPP_WARN(logger_, "the robot armed for a request that was stopped or given up: stopping it");
    AskToStop([](std::optional<Refusal> /*refusal*/, std::string_view /*detail*/) {});
    return;
  }
  RCLCPP_WARN(logger_, "arm: %s", t_response.message.c_str());
  Tell(t_call->waiting, t_response.success ? std::nullopt : std::optional(Refusal::kRobotRefused), t_response.message);
  t_call->waiting.clear();
}

void CommandRelay::Send(const GaitChange& t_change, const Reply& t_reply) {
  if (gait_publisher_->get_subscription_count() == 0) {
    t_reply(Refusal::kRobotUnreachable, "no hexapod_gait on the ROS graph");
    return;
  }
  hexapod_msgs::msg::GaitSettings message;
  message.gait = t_change.gait;
  message.speed = t_change.speed;
  gait_publisher_->publish(message);
  t_reply(std::nullopt, {});
}

void CommandRelay::Send(const ServoSpeed& t_speed, const Reply& t_reply) {
  // Also because it would be kept, and slow the robot down whenever its servos are switched on.
  if (interval_publisher_->get_subscription_count() == 0) {
    t_reply(Refusal::kRobotUnreachable, "no hexapod_servomotor on the ROS graph");
    return;
  }
  std_msgs::msg::UInt32 message;
  message.data = t_speed.interval_ms;
  interval_publisher_->publish(message);
  t_reply(std::nullopt, {});
}

void CommandRelay::OnTimer() {
  const std::scoped_lock lock(mutex_);
  const auto now = Clock::now();
  if (arm_ && now >= arm_->deadline) {
    RCLCPP_ERROR(logger_, "the bridge did not answer an arm, which is given up");
    // Whoever asked is told that it failed, so it must not come true later. The request is kept
    // by its client for that: its answer, whenever it comes, leads to OnArmAnswer().
    arm_->undo = true;
    Tell(arm_->waiting, Refusal::kNoAnswer, "the bridge did not confirm it");
    arm_->waiting.clear();
    arm_.reset();
  }
  if (stop_ && now >= stop_->deadline) {
    RCLCPP_ERROR(logger_, "the bridge did not confirm a stop");
    Tell(stop_->waiting, Refusal::kNoAnswer, "sent, but the bridge did not confirm it");
    stop_->waiting.clear();
    stop_client_->prune_pending_requests();
    EndStop();
  }
}

}  // namespace hexapod::gateway
