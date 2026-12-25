/**
 * @file bridge_node.cc
 * @author Francesco Argentieri (francesco.argentieri89@gmail.com)
 * @brief Implementation of the ZeroMQ to ROS 2 pose bridge.
 * @version 0.3.0
 * @date 2026-08-10
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "hexapod_bridge/bridge_node.h"

#include <fmt/format.h>

#include <chrono>
#include <stdexcept>
#include <utility>

#include "hexapod_bridge/joypad_wire.h"
#include "hexapod_bridge/wire_format.h"

namespace hexapod::bridge {

namespace {

const std::string kDefaultEndpoint{"tcp://0.0.0.0:5556"};
const std::string kDefaultJoypadEndpoint{"tcp://0.0.0.0:5557"};
const std::string kDefaultOutputTopic{"joint_command"};
const std::string kTopicJoypadState{"joypad/state"};
const std::string kTopicMotionEnabled{"motion_enabled"};
const std::string kTopicServoReady{"servo_ready"};
const std::string kTopicWriteInterval{"write_interval"};

constexpr int kDefaultPollPeriodMs{5};
constexpr int kDefaultStreamTimeoutMs{500};

/** @brief How often `motion_enabled` is repeated; the servo node waits 300 ms. */
constexpr std::chrono::milliseconds kEnabledPeriod{100};

/** @brief The joypad repeats its state at 20 Hz, so this long means it is gone. */
constexpr std::chrono::milliseconds kJoypadTimeout{1000};

/** @brief Depth of one: the newest pose is the only one worth keeping. */
constexpr int kQueueDepth{1};

/** @brief How often a repeated rejection may be logged, in milliseconds. */
constexpr int kLogThrottleMs{2000};

/** @brief A stop followed at once by a start must not be lost in the queue. */
constexpr int kGateQueueDepth{10};

/** @brief Joypad input is sparse, but a press must not be dropped under load. */
constexpr int kJoypadQueueDepth{10};

}  // namespace

BridgeNode::BridgeNode() : Node("hexapod_bridge"), context_{1} {
  DeclareParameters();
  OpenSocket();
  OpenJoypadSocket();

  joint_publisher_ = create_publisher<sensor_msgs::msg::JointState>(output_topic_, rclcpp::QoS(kQueueDepth));

  enabled_publisher_ = create_publisher<std_msgs::msg::Bool>(kTopicMotionEnabled, rclcpp::QoS(kGateQueueDepth));
  interval_publisher_ =
      create_publisher<std_msgs::msg::UInt32>(kTopicWriteInterval, rclcpp::QoS(kQueueDepth).transient_local());

  servo_subscriber_ =
      create_subscription<std_msgs::msg::Bool>(kTopicServoReady, rclcpp::QoS(kGateQueueDepth),
                                               [this](const std_msgs::msg::Bool& message) { OnServoReady(message); });

  // Always subscribed, whether or not the state is also sent on: STOP is in it.
  state_subscriber_ = create_subscription<hexapod_msgs::msg::JoypadState>(
      kTopicJoypadState, rclcpp::QoS(kJoypadQueueDepth),
      [this](const hexapod_msgs::msg::JoypadState& message) { OnJoypadState(message); });

  arm_service_ = create_service<std_srvs::srv::Trigger>(
      "~/arm", [this](const std_srvs::srv::Trigger::Request::SharedPtr& /*request*/,
                      const std_srvs::srv::Trigger::Response::SharedPtr& response) { HandleArm(*response); });
  stop_service_ = create_service<std_srvs::srv::Trigger>(
      "~/stop", [this](const std_srvs::srv::Trigger::Request::SharedPtr& /*request*/,
                       const std_srvs::srv::Trigger::Response::SharedPtr& response) { HandleStop(*response); });

  enabled_timer_ = create_wall_timer(kEnabledPeriod, [this]() { PublishMotionEnabled(); });

  const auto poll_period = std::chrono::milliseconds{get_parameter("poll_period_ms").as_int()};
  poll_timer_ = create_wall_timer(poll_period, [this]() { PollSocket(); });

  RCLCPP_INFO(get_logger(), "listening on %s, publishing %s", endpoint_.c_str(), output_topic_.c_str());
  RCLCPP_INFO(get_logger(), "stopped: press start, or call ~/arm, once poses are arriving; playstation stops");
}

BridgeNode::~BridgeNode() {
  // Closing the socket before the context is destroyed keeps the destructor
  // from blocking on a peer that is still connected.
  try {
    socket_.close();
    joypad_socket_.close();
  } catch (const zmq::error_t& error) {
    RCLCPP_ERROR(get_logger(), "closing the socket failed: %s", error.what());
  }
}

void BridgeNode::DeclareParameters() {
  endpoint_ = declare_parameter<std::string>("endpoint", kDefaultEndpoint);
  if (endpoint_.empty()) {
    throw std::invalid_argument("endpoint must not be empty");
  }

  joypad_endpoint_ = declare_parameter<std::string>("joypad_endpoint", kDefaultJoypadEndpoint);

  output_topic_ = declare_parameter<std::string>("output_topic", kDefaultOutputTopic);
  if (output_topic_.empty()) {
    throw std::invalid_argument("output_topic must not be empty");
  }

  bind_ = declare_parameter<bool>("bind", true);

  const auto poll_period_ms = declare_parameter<int>("poll_period_ms", kDefaultPollPeriodMs);
  if (poll_period_ms <= 0) {
    throw std::invalid_argument("poll_period_ms must be greater than zero");
  }

  const auto stream_timeout_ms = declare_parameter<int>("stream_timeout_ms", kDefaultStreamTimeoutMs);
  if (stream_timeout_ms <= 0) {
    throw std::invalid_argument("stream_timeout_ms must be greater than zero");
  }
  gate_.emplace(std::chrono::milliseconds{stream_timeout_ms});
}

void BridgeNode::OpenSocket() {
  socket_ = zmq::socket_t{context_, zmq::socket_type::sub};

  // CONFLATE keeps only the most recent message, and must be set before the
  // endpoint is opened. It is what stops a stalled link from queueing poses
  // the robot would later replay in a burst. With a subscriber it only works
  // against an empty subscription, so no topic filter is offered.
  socket_.set(zmq::sockopt::conflate, 1);
  socket_.set(zmq::sockopt::subscribe, "");

  if (bind_) {
    socket_.bind(endpoint_);
  } else {
    socket_.connect(endpoint_);
  }
}

void BridgeNode::OpenJoypadSocket() {
  if (joypad_endpoint_.empty()) {
    RCLCPP_INFO(get_logger(), "joypad_endpoint is empty, the joypad is not sent to the animation package");
    return;
  }

  joypad_socket_ = zmq::socket_t{context_, zmq::socket_type::pub};

  // Only the newest state matters to a rig, as with the poses. No linger, so
  // an absent peer cannot delay the shutdown.
  joypad_socket_.set(zmq::sockopt::conflate, 1);
  joypad_socket_.set(zmq::sockopt::linger, 0);
  joypad_socket_.bind(joypad_endpoint_);

  RCLCPP_INFO(get_logger(), "sending the joypad on %s", joypad_endpoint_.c_str());
}

void BridgeNode::PollSocket() {
  DrainSocket();
  const auto now = MotionGate::Clock::now();
  ReportStop(gate_->Update(now));
  WatchJoypad(now);
}

void BridgeNode::DrainSocket() {
  zmq::message_t message;

  // CONFLATE leaves at most one message waiting, but the loop costs nothing and
  // keeps the node correct if the option is ever turned off.
  while (true) {
    zmq::recv_result_t received{};
    try {
      received = socket_.recv(message, zmq::recv_flags::dontwait);
    } catch (const zmq::error_t& error) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "receive failed: %s", error.what());
      return;
    }

    if (!received.has_value()) {
      return;
    }

    HandlePayload(message.to_string_view());
  }
}

void BridgeNode::HandlePayload(const std::string_view t_payload) {
  JointPose pose{};
  try {
    pose = WireFormat::Decode(t_payload);
  } catch (const std::exception& error) {
    ++rejected_;
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "rejected a payload (%lu so far): %s",
                          static_cast<unsigned long>(rejected_), error.what());
    return;
  }

  if (seen_sequence_ && pose.sequence > last_sequence_ + 1) {
    RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs,
                         "sequence jumped from %lu to %lu, %lu pose(s) were dropped in flight",
                         static_cast<unsigned long>(last_sequence_), static_cast<unsigned long>(pose.sequence),
                         static_cast<unsigned long>(pose.sequence - last_sequence_ - 1));
  }
  last_sequence_ = pose.sequence;
  seen_sequence_ = true;

  ReportStop(gate_->NotePose(MotionGate::Clock::now()));
  if (!gate_->Armed()) {
    // Dropped, not kept: a pose must never be carried out after the fact.
    return;
  }
  ForwardWriteInterval(pose.write_interval_ms);

  sensor_msgs::msg::JointState command;
  command.header.stamp = this->now();
  command.name = std::move(pose.names);
  command.position.reserve(pose.degrees.size());
  for (const auto degrees : pose.degrees) {
    command.position.push_back(WireFormat::DegreesToRadians(degrees));
  }

  joint_publisher_->publish(command);
  ++forwarded_;
}

void BridgeNode::OnJoypadState(const hexapod_msgs::msg::JoypadState& t_message) {
  const auto now = MotionGate::Clock::now();
  last_joypad_ = now;
  if (joypad_missed_) {
    joypad_missed_ = false;
    RCLCPP_INFO(get_logger(), "the joypad is back, playstation stops the robot again");
  }

  const auto outcome = gate_->NoteButtons(t_message.playstation, t_message.start, now);
  ReportStop(outcome.stopped);
  if (outcome.arm_requested) {
    ReportArm(outcome.refusal);
  }

  if (joypad_socket_) {
    SendJoypadState(t_message);
  }
}

void BridgeNode::SendJoypadState(const hexapod_msgs::msg::JoypadState& t_message) {
  JoypadSnapshot snapshot;
  snapshot.sequence = joypad_sequence_;
  snapshot.left_stick = {.x = t_message.left_x, .y = t_message.left_y};
  snapshot.right_stick = {.x = t_message.right_x, .y = t_message.right_y};
  snapshot.l2 = t_message.l2;
  snapshot.r2 = t_message.r2;
  snapshot.cross = t_message.cross;
  snapshot.circle = t_message.circle;
  snapshot.triangle = t_message.triangle;
  snapshot.square = t_message.square;
  snapshot.l1 = t_message.l1;
  snapshot.r1 = t_message.r1;
  snapshot.select = t_message.select;
  snapshot.start = t_message.start;
  snapshot.playstation = t_message.playstation;
  snapshot.l3 = t_message.l3;
  snapshot.r3 = t_message.r3;
  snapshot.up = t_message.up;
  snapshot.down = t_message.down;
  snapshot.left = t_message.left;
  snapshot.right = t_message.right;

  // Nothing is repeated on a timer: when the joypad goes quiet so does the
  // socket, and that silence is what tells the receiver to stop the rig.
  try {
    joypad_socket_.send(zmq::buffer(JoypadWire::Encode(snapshot)), zmq::send_flags::dontwait);
    ++joypad_sequence_;
  } catch (const std::exception& error) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "the joypad state was not sent: %s",
                          error.what());
  }
}

void BridgeNode::OnServoReady(const std_msgs::msg::Bool& t_message) {
  ReportStop(gate_->NoteServo(t_message.data, MotionGate::Clock::now()));
}

void BridgeNode::HandleArm(std_srvs::srv::Trigger::Response& t_response) {
  const auto refusal = gate_->Arm(MotionGate::Clock::now());
  ReportArm(refusal);
  t_response.success = refusal == MotionGate::Refusal::kNone;
  t_response.message = MotionGate::Describe(refusal);
}

void BridgeNode::HandleStop(std_srvs::srv::Trigger::Response& t_response) {
  gate_->Stop();
  PublishMotionEnabled();
  RCLCPP_WARN(get_logger(), "stopped on request, arm again to move");
  t_response.success = true;
  t_response.message = "stopped";
}

void BridgeNode::ReportArm(const MotionGate::Refusal t_refusal) {
  if (t_refusal != MotionGate::Refusal::kNone) {
    RCLCPP_WARN(get_logger(), "not armed: %s", std::string{MotionGate::Describe(t_refusal)}.c_str());
    return;
  }
  RCLCPP_WARN(get_logger(), "ARMED: the streamed poses move the robot");
  PublishMotionEnabled();
}

void BridgeNode::ReportStop(const MotionGate::StopCause t_cause) {
  if (t_cause == MotionGate::StopCause::kNone) {
    return;
  }
  PublishMotionEnabled();
  RCLCPP_WARN(get_logger(), "stopped: %s. Arm again to move", std::string{MotionGate::Describe(t_cause)}.c_str());
}

void BridgeNode::PublishMotionEnabled() {
  std_msgs::msg::Bool message;
  message.data = gate_->Armed();
  enabled_publisher_->publish(message);
}

void BridgeNode::WatchJoypad(const MotionGate::TimePoint t_now) {
  if (joypad_missed_ || !gate_->Armed() || !last_joypad_.has_value() || t_now - *last_joypad_ <= kJoypadTimeout) {
    return;
  }
  joypad_missed_ = true;
  RCLCPP_WARN(get_logger(),
              "the joypad is gone and STOP with it; the robot keeps following the poses. To stop it, stop the sender, "
              "call ~/stop or cut the power");
}

void BridgeNode::ForwardWriteInterval(const std::optional<std::uint32_t> t_requested_ms) {
  const auto requested = t_requested_ms.value_or(0);
  if (requested == write_interval_ms_) {
    return;
  }
  write_interval_ms_ = requested;
  std_msgs::msg::UInt32 message;
  message.data = requested;
  interval_publisher_->publish(message);
}

std::uint64_t BridgeNode::RejectedCount() const noexcept { return rejected_; }

std::uint64_t BridgeNode::ForwardedCount() const noexcept { return forwarded_; }

}  // namespace hexapod::bridge
