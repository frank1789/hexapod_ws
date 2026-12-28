/**
 * @file command_relay.cc
 * @brief Carries the orders of the clients to the nodes that decide about them.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/command_relay.h"

#include <algorithm>
#include <exception>
#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace hexapod::gateway {

namespace {

// rclcpp takes no other type of callback.
using StopClient = rclcpp::Client<std_srvs::srv::Trigger>;
using ArmClient = rclcpp::Client<hexapod_msgs::srv::ArmWithTicket>;

constexpr const char* kStopService = "/hexapod_bridge/stop";
constexpr const char* kArmService = "/hexapod_bridge/arm_with_ticket";
constexpr const char* kTicketTopic = "/hexapod_bridge/arm_ticket";
constexpr const char* kGaitTopic = "/gait/settings";
constexpr const char* kIntervalTopic = "/write_interval";

// As the bridge publishes them; the servo node reads its topic as transient local only.
constexpr int kGaitDepth = 10;

// How closely the limit of an answer is kept.
constexpr auto kTimerPeriod = std::chrono::milliseconds(50);

constexpr std::string_view kNoBridge = "no hexapod_bridge on the ROS graph";
constexpr std::string_view kNoTicket = "hexapod_bridge hands out no ticket: silent, or older than this gateway";
constexpr std::string_view kNotSent = "it could not be sent";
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
      arm_client_(t_node->create_client<ArmWithTicket>(kArmService)),
      gait_publisher_(t_node->create_publisher<hexapod_msgs::msg::GaitSettings>(kGaitTopic, rclcpp::QoS(kGaitDepth))),
      interval_publisher_(
          t_node->create_publisher<std_msgs::msg::UInt32>(kIntervalTopic, rclcpp::QoS(1).transient_local())),
      ticket_subscriber_(t_node->create_subscription<hexapod_msgs::msg::ArmTicket>(
          kTicketTopic, rclcpp::QoS(1),
          [this](const hexapod_msgs::msg::ArmTicket& t_message) { OnTicket(t_message); })),
      timer_(t_node->create_wall_timer(kTimerPeriod, [this] {
        const std::scoped_lock lock(mutex_);
        GiveUpWhatIsLate();
      })) {}

void CommandRelay::Act(const Order& t_order, const std::string& t_peer, Reply t_reply) {
  if (std::holds_alternative<Stop>(t_order)) {
    SendStop(t_peer, std::move(t_reply));
    return;
  }
  const std::scoped_lock lock(mutex_);
  // Nobody is asked who they are, so the log at least says where it came from.
  const auto log = [this, &t_peer](const std::string& t_what) {
    RCLCPP_WARN(logger_, "%s asks for: %s", t_peer.c_str(), t_what.c_str());
  };
  std::visit(Match{[](const Stop&) {},
                   [&](const Arm&) {
                     log("arm");
                     SendArm(std::move(t_reply));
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

void CommandRelay::SendStop(const std::string& t_peer, Reply t_reply) {
  const auto call =
      std::make_shared<Call>(Call{.deadline = Clock::now() + answer_limit_, .waiting = {std::move(t_reply)}});
  bool is_sent = false;
  bool is_heard = false;
  try {
    is_heard = stop_client_->service_is_ready();
    // Also when it is not: the graph may know less than there is.
    call->request =
        stop_client_
            ->async_send_request(std::make_shared<Trigger::Request>(),
                                 StopClient::CallbackType([this, call](const StopClient::SharedFuture& t_future) {
                                   OnStopAnswer(call, *t_future.get());
                                 }))
            .request_id;
    is_sent = true;
  } catch (const std::exception& error) {
    RCLCPP_ERROR(logger_, "a stop was not sent: %s", error.what());
  }

  const std::scoped_lock lock(mutex_);
  // Here too: the timer does not run when the executor hangs.
  GiveUpWhatIsLate();
  if (stops_.empty()) {
    // Many at once make one line; they are not limited in number.
    RCLCPP_WARN(logger_, "%s asks for: stop", t_peer.c_str());
  }
  AbandonArm(Refusal::kStopped, kStopFirst);
  if (call->waiting.empty()) {
    return;  // answered already
  }
  if (is_sent && is_heard) {
    stops_.push_back(call);
    return;
  }
  if (is_sent) {
    stop_client_->remove_pending_request(call->request);
  }
  // At once: somebody has to reach for the joypad or the power switch.
  Tell(std::exchange(call->waiting, {}), Refusal::kRobotUnreachable, is_sent ? kNoBridge : kNotSent);
}

void CommandRelay::OnStopAnswer(const std::shared_ptr<Call>& t_call, const Trigger::Response& t_response) {
  const std::scoped_lock lock(mutex_);
  std::erase(stops_, t_call);
  Tell(std::exchange(t_call->waiting, {}), t_response.success ? std::nullopt : std::optional(Refusal::kRobotRefused),
       t_response.message);
}

void CommandRelay::SendArm(Reply t_reply) {
  GiveUpWhatIsLate();
  if (!stops_.empty()) {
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
  const auto now = Clock::now();
  if (!ticket_ || now - ticket_->heard >= ticket_->valid) {
    t_reply(Refusal::kRobotUnreachable, kNoTicket);
    return;
  }
  const auto request = std::make_shared<ArmWithTicket::Request>();
  request->ticket = ticket_->number;
  // Not before the ticket has ended: whoever is told that nothing was confirmed can rely on
  // this request not arming the robot any more.
  const auto call = std::make_shared<Call>(
      Call{.deadline = now + std::max(answer_limit_, ticket_->valid), .waiting = {std::move(t_reply)}});
  try {
    call->request = arm_client_
                        ->async_send_request(
                            request, ArmClient::CallbackType([this, call](const ArmClient::SharedFuture& t_future) {
                              OnArmAnswer(call, *t_future.get());
                            }))
                        .request_id;
  } catch (const std::exception& error) {
    RCLCPP_ERROR(logger_, "an arm was not sent: %s", error.what());
    Tell(call->waiting, Refusal::kRobotUnreachable, kNotSent);
    return;
  }
  arm_ = call;
}

void CommandRelay::OnArmAnswer(const std::shared_ptr<Call>& t_call, const ArmWithTicket::Response& t_response) {
  const std::scoped_lock lock(mutex_);
  RCLCPP_WARN(logger_, "arm: %s", t_response.message.c_str());
  if (arm_ == t_call) {
    arm_.reset();
  }
  Tell(std::exchange(t_call->waiting, {}), t_response.success ? std::nullopt : std::optional(Refusal::kRobotRefused),
       t_response.message);
}

void CommandRelay::OnTicket(const hexapod_msgs::msg::ArmTicket& t_message) {
  const std::scoped_lock lock(mutex_);
  ticket_ =
      Ticket{.number = t_message.ticket, .valid = std::chrono::milliseconds(t_message.valid_ms), .heard = Clock::now()};
}

void CommandRelay::AbandonArm(const Refusal t_refusal, const std::string_view t_detail) {
  if (!arm_) {
    return;
  }
  arm_client_->remove_pending_request(arm_->request);
  Tell(std::exchange(arm_->waiting, {}), t_refusal, t_detail);
  arm_.reset();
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

void CommandRelay::GiveUpWhatIsLate() {
  const auto now = Clock::now();
  if (arm_ && now >= arm_->deadline) {
    RCLCPP_ERROR(logger_, "the bridge did not answer an arm, whose ticket has ended");
    AbandonArm(Refusal::kNoAnswer, "the bridge did not confirm it");
  }
  // In the order they were sent, with the same limit for each.
  while (!stops_.empty() && now >= stops_.front()->deadline) {
    RCLCPP_ERROR(logger_, "the bridge did not confirm a stop");
    stop_client_->remove_pending_request(stops_.front()->request);
    Tell(std::exchange(stops_.front()->waiting, {}), Refusal::kNoAnswer, "sent, but the bridge did not confirm it");
    stops_.erase(stops_.begin());
  }
}

}  // namespace hexapod::gateway
