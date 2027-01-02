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
#include <random>
#include <stdexcept>
#include <utility>

#include "hexapod_bridge/gait_wire.h"
#include "hexapod_bridge/joypad_wire.h"
#include "hexapod_bridge/walk_angles.h"
#include "hexapod_bridge/wire_format.h"

namespace hexapod::bridge {

namespace {

const std::string kDefaultEndpoint{"tcp://0.0.0.0:5556"};
const std::string kDefaultJoypadEndpoint{"tcp://0.0.0.0:5557"};
const std::string kDefaultGaitEndpoint{"tcp://0.0.0.0:5558"};
const std::string kDefaultGaitSettingsEndpoint{"tcp://0.0.0.0:5559"};
const std::string kDefaultOutputTopic{"joint_command"};
const std::string kTopicJoypadState{"joypad/state"};
const std::string kTopicGaitState{"gait/state"};
const std::string kTopicGaitSettings{"gait/settings"};
const std::string kTopicMotionEnabled{"motion_enabled"};
const std::string kTopicServoReady{"servo_ready"};
const std::string kTopicWriteInterval{"write_interval"};
const std::string kTopicWalkAngles{"gait/joint_angles"};
const std::string kTopicPoseSource{"pose_source"};

constexpr int kDefaultPollPeriodMs{5};
constexpr int kDefaultStreamTimeoutMs{500};

constexpr int kDefaultTicketMs{1000};
/** @brief Half of it is what a request surely has, and tickets go out every 100 ms. */
constexpr int kMinTicketMs{400};
/** @brief The longest a request to arm may still come true. */
constexpr int kMaxTicketMs{5000};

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

std::uint64_t Seed() {
  std::random_device device;
  return std::uniform_int_distribution<std::uint64_t>{}(device);
}

}  // namespace

BridgeNode::BridgeNode() : Node("hexapod_bridge"), context_{1} {
  DeclareParameters();
  OpenSocket();
  OpenPublisher(&joypad_socket_, joypad_endpoint_, "joypad");
  OpenPublisher(&gait_socket_, get_parameter("gait_endpoint").as_string(), "walk");
  OpenGaitSettingsSocket();

  joint_publisher_ = create_publisher<sensor_msgs::msg::JointState>(output_topic_, rclcpp::QoS(kQueueDepth));

  enabled_publisher_ = create_publisher<std_msgs::msg::Bool>(kTopicMotionEnabled, rclcpp::QoS(kGateQueueDepth));
  interval_publisher_ =
      create_publisher<std_msgs::msg::UInt32>(kTopicWriteInterval, rclcpp::QoS(kQueueDepth).transient_local());

  source_publisher_ = create_publisher<std_msgs::msg::String>(kTopicPoseSource, rclcpp::QoS(kGateQueueDepth));

  if (get_parameter("walk_from_gait").as_bool()) {
    // One, as with the conflated socket: a step that waited must not count as a fresh one.
    walk_subscriber_ = create_subscription<sensor_msgs::msg::JointState>(
        kTopicWalkAngles, rclcpp::QoS(1),
        [this](const sensor_msgs::msg::JointState& message) { OnWalkAngles(message); });
    RCLCPP_WARN(get_logger(), "the walk of the joypad moves the robot too, once armed, when Maya sends no poses");
  }

  servo_subscriber_ =
      create_subscription<std_msgs::msg::Bool>(kTopicServoReady, rclcpp::QoS(kGateQueueDepth),
                                               [this](const std_msgs::msg::Bool& message) { OnServoReady(message); });

  // Always subscribed, whether or not the state is also sent on: STOP is in it.
  state_subscriber_ = create_subscription<hexapod_msgs::msg::JoypadState>(
      kTopicJoypadState, rclcpp::QoS(kJoypadQueueDepth),
      [this](const hexapod_msgs::msg::JoypadState& message) { OnJoypadState(message); });

  if (gait_socket_) {
    gait_subscriber_ = create_subscription<hexapod_msgs::msg::GaitState>(
        kTopicGaitState, rclcpp::QoS(kQueueDepth),
        [this](const hexapod_msgs::msg::GaitState& message) { SendGaitState(message); });
  }
  gait_settings_publisher_ =
      create_publisher<hexapod_msgs::msg::GaitSettings>(kTopicGaitSettings, rclcpp::QoS(kGateQueueDepth));

  arm_service_ = create_service<std_srvs::srv::Trigger>(
      "~/arm", [this](const std_srvs::srv::Trigger::Request::SharedPtr& /*request*/,
                      const std_srvs::srv::Trigger::Response::SharedPtr& response) { HandleArm(*response); });
  stop_service_ = create_service<std_srvs::srv::Trigger>(
      "~/stop", [this](const std_srvs::srv::Trigger::Request::SharedPtr& /*request*/,
                       const std_srvs::srv::Trigger::Response::SharedPtr& response) { HandleStop(*response); });

  ticket_publisher_ = create_publisher<hexapod_msgs::msg::ArmTicket>("~/arm_ticket", rclcpp::QoS(kQueueDepth));
  ticket_arm_service_ = create_service<hexapod_msgs::srv::ArmWithTicket>(
      "~/arm_with_ticket", [this](const hexapod_msgs::srv::ArmWithTicket::Request::SharedPtr& request,
                                  const hexapod_msgs::srv::ArmWithTicket::Response::SharedPtr& response) {
        HandleArmWithTicket(request->ticket, *response);
      });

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
    gait_socket_.close();
    gait_settings_socket_.close();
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

  declare_parameter<std::string>("gait_endpoint", kDefaultGaitEndpoint);
  declare_parameter<std::string>("gait_settings_endpoint", kDefaultGaitSettingsEndpoint);

  output_topic_ = declare_parameter<std::string>("output_topic", kDefaultOutputTopic);
  if (output_topic_.empty()) {
    throw std::invalid_argument("output_topic must not be empty");
  }

  bind_ = declare_parameter<bool>("bind", true);

  declare_parameter<bool>("walk_from_gait", false);

  servos_.emplace(declare_parameter<bool>("without_servos", false), ServoPresence::Clock::now());

  const auto poll_period_ms = declare_parameter<int>("poll_period_ms", kDefaultPollPeriodMs);
  if (poll_period_ms <= 0) {
    throw std::invalid_argument("poll_period_ms must be greater than zero");
  }

  const auto stream_timeout_ms = declare_parameter<int>("stream_timeout_ms", kDefaultStreamTimeoutMs);
  if (stream_timeout_ms <= 0) {
    throw std::invalid_argument("stream_timeout_ms must be greater than zero");
  }
  const auto ticket_ms = declare_parameter<int>("arm_ticket_ms", kDefaultTicketMs);
  if (ticket_ms < kMinTicketMs || ticket_ms > kMaxTicketMs) {
    throw std::invalid_argument(fmt::format("arm_ticket_ms must be {} to {}", kMinTicketMs, kMaxTicketMs));
  }
  ticket_ms_ = static_cast<std::uint32_t>(ticket_ms);
  sources_.emplace(std::chrono::milliseconds{stream_timeout_ms});
  gate_.emplace(std::chrono::milliseconds{stream_timeout_ms}, ArmTickets{std::chrono::milliseconds{ticket_ms}, Seed()});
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

void BridgeNode::OpenPublisher(zmq::socket_t* t_socket, const std::string& t_endpoint, const char* t_what) {
  if (t_endpoint.empty()) {
    RCLCPP_INFO(get_logger(), "no endpoint for the %s, it is not sent to the animation package", t_what);
    return;
  }

  *t_socket = zmq::socket_t{context_, zmq::socket_type::pub};

  // Only the newest state matters to a rig, as with the poses. No linger, so
  // an absent peer cannot delay the shutdown.
  t_socket->set(zmq::sockopt::conflate, 1);
  t_socket->set(zmq::sockopt::linger, 0);
  t_socket->bind(t_endpoint);

  RCLCPP_INFO(get_logger(), "sending the %s on %s", t_what, t_endpoint.c_str());
}

void BridgeNode::OpenGaitSettingsSocket() {
  const auto endpoint = get_parameter("gait_settings_endpoint").as_string();
  if (endpoint.empty()) {
    RCLCPP_INFO(get_logger(), "gait_settings_endpoint is empty, the walk is changed with the joypad only");
    return;
  }
  gait_settings_socket_ = zmq::socket_t{context_, zmq::socket_type::sub};
  gait_settings_socket_.set(zmq::sockopt::conflate, 1);
  gait_settings_socket_.set(zmq::sockopt::subscribe, "");
  gait_settings_socket_.bind(endpoint);
  RCLCPP_INFO(get_logger(), "taking changes to the walk on %s", endpoint.c_str());
}

void BridgeNode::PollSocket() {
  DrainSocket();
  DrainGaitSettings();
  const auto now = MotionGate::Clock::now();
  sources_->Update(now);
  ReportSource();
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

  if (pose.worked_out) {
    if (const auto servos = LookForServos(); servos != Servos::kAbsent) {
      ++rejected_;
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs,
                            "refused a pose (%lu so far): its mapping is worked out, not measured, and the servo node "
                            "is %s, not known to be absent",
                            static_cast<unsigned long>(rejected_), std::string{NameOf(servos)}.c_str());
      return;
    }
  }

  if (seen_sequence_ && pose.sequence > last_sequence_ + 1) {
    RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs,
                         "sequence jumped from %lu to %lu, %lu pose(s) were dropped in flight",
                         static_cast<unsigned long>(last_sequence_), static_cast<unsigned long>(pose.sequence),
                         static_cast<unsigned long>(pose.sequence - last_sequence_ - 1));
  }
  last_sequence_ = pose.sequence;
  seen_sequence_ = true;

  if (!TakePose(PoseSource::kMaya)) {
    return;
  }
  std::vector<double> radians;
  radians.reserve(pose.degrees.size());
  for (const auto degrees : pose.degrees) {
    radians.push_back(WireFormat::DegreesToRadians(degrees));
  }
  PublishPose(std::move(pose.names), std::move(radians), pose.write_interval_ms);
}

Servos BridgeNode::LookForServos() {
  // Only the servo node offers the first and reads the second. Two, because they are found one by one.
  if (count_publishers(kTopicServoReady) > 0 || count_subscribers(kTopicWriteInterval) > 0) {
    servos_->NoteSeen();
  }
  return servos_->Now(ServoPresence::Clock::now());
}

void BridgeNode::OnWalkAngles(const sensor_msgs::msg::JointState& t_message) {
  try {
    CheckWalkAngles(t_message.name, t_message.position);
  } catch (const std::invalid_argument& error) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "refused a pose of the walk: %s", error.what());
    return;
  }
  if (TakePose(PoseSource::kWalk)) {
    // The walk asks for no update speed, so what Maya asked for ends with Maya.
    PublishPose(t_message.name, t_message.position, std::nullopt);
  }
}

bool BridgeNode::TakePose(const PoseSource t_source) {
  const auto now = MotionGate::Clock::now();
  // A pose of either source keeps the gate open: the owner decided that a change between
  // them does not stop the robot. With both silent it closes.
  ReportStop(gate_->NotePose(now));
  const bool followed = sources_->Note(t_source, now);
  ReportSource();
  // Dropped, not kept, when stopped: a pose must never be carried out after the fact.
  return followed && gate_->Armed();
}

void BridgeNode::PublishPose(std::vector<std::string> t_names, std::vector<double> t_radians,
                             const std::optional<std::uint32_t> t_write_interval_ms) {
  ForwardWriteInterval(t_write_interval_ms);
  sensor_msgs::msg::JointState command;
  command.header.stamp = this->now();
  command.name = std::move(t_names);
  command.position = std::move(t_radians);
  joint_publisher_->publish(command);
  ++forwarded_;
}

void BridgeNode::ReportSource() {
  const auto source = sources_->followed();
  if (source == reported_source_) {
    return;
  }
  // Every change is logged: with the robot armed it is a jump in the pose it is asked for.
  RCLCPP_WARN(get_logger(), "the poses come from: %s, before: %s%s", std::string{NameOf(source)}.c_str(),
              std::string{NameOf(reported_source_)}.c_str(), gate_->Armed() ? ". The robot is armed" : "");
  reported_source_ = source;
  PublishMotionEnabled();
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
  snapshot.tilt = {.known = t_message.tilt_known, .roll = t_message.tilt_roll, .pitch = t_message.tilt_pitch};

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

void BridgeNode::SendGaitState(const hexapod_msgs::msg::GaitState& t_message) {
  GaitSnapshot snapshot;
  snapshot.sequence = gait_sequence_;
  snapshot.gait = t_message.gait;
  snapshot.selected = t_message.selected;
  snapshot.speed = t_message.speed;
  snapshot.step_length = t_message.step_length;
  snapshot.step_height = t_message.step_height;
  snapshot.step_length_min = t_message.step_length_min;
  snapshot.step_length_max = t_message.step_length_max;
  snapshot.step_height_min = t_message.step_height_min;
  snapshot.step_height_max = t_message.step_height_max;
  snapshot.walking = t_message.walking;
  snapshot.servos = LookForServos();
  snapshot.base = {t_message.base_x, t_message.base_y, t_message.base_yaw};
  for (std::size_t leg = 0; leg < GaitSnapshot::kLegCount; ++leg) {
    snapshot.feet.at(leg) = {t_message.foot_x.at(leg), t_message.foot_y.at(leg), t_message.foot_z.at(leg)};
  }
  try {
    gait_socket_.send(zmq::buffer(GaitWire::Encode(snapshot)), zmq::send_flags::dontwait);
    ++gait_sequence_;
  } catch (const std::exception& error) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "the walk was not sent: %s", error.what());
  }
}

void BridgeNode::DrainGaitSettings() {
  if (!gait_settings_socket_) {
    return;
  }
  zmq::message_t message;
  try {
    while (gait_settings_socket_.recv(message, zmq::recv_flags::dontwait).has_value()) {
      const auto request = GaitWire::DecodeSettings(message.to_string_view());
      hexapod_msgs::msg::GaitSettings settings;
      settings.gait = request.gait;
      settings.speed = request.speed;
      settings.step_length = request.step_length;
      settings.step_height = request.step_height;
      gait_settings_publisher_->publish(settings);
    }
  } catch (const std::exception& error) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "refused a change to the walk: %s", error.what());
  }
}

void BridgeNode::OnServoReady(const std_msgs::msg::Bool& t_message) {
  servos_->NoteSeen();
  ReportStop(gate_->NoteServo(t_message.data, MotionGate::Clock::now()));
}

void BridgeNode::HandleArm(std_srvs::srv::Trigger::Response& t_response) {
  const auto refusal = gate_->Arm(MotionGate::Clock::now());
  ReportArm(refusal);
  t_response.success = refusal == MotionGate::Refusal::kNone;
  t_response.message = MotionGate::Describe(refusal);
}

void BridgeNode::HandleArmWithTicket(const std::uint64_t t_ticket,
                                     hexapod_msgs::srv::ArmWithTicket::Response& t_response) {
  const auto refusal = gate_->ArmWithTicket(t_ticket, MotionGate::Clock::now());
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
  RCLCPP_WARN(get_logger(), "ARMED: the poses move the robot, from: %s",
              std::string{NameOf(sources_->followed())}.c_str());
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

  std_msgs::msg::String source;
  source.data = NameOf(sources_->followed());
  source_publisher_->publish(source);

  hexapod_msgs::msg::ArmTicket ticket;
  ticket.ticket = gate_->Ticket(MotionGate::Clock::now());
  ticket.valid_ms = ticket_ms_;
  ticket_publisher_->publish(ticket);
}

void BridgeNode::WatchJoypad(const MotionGate::TimePoint t_now) {
  if (joypad_missed_ || !gate_->Armed() || !last_joypad_.has_value() || t_now - *last_joypad_ <= kJoypadTimeout) {
    return;
  }
  joypad_missed_ = true;
  RCLCPP_WARN(get_logger(),
              "the joypad is gone and STOP with it; the robot stays armed and keeps following the poses. To stop it, "
              "%scall ~/stop or cut the power",
              // With the walk as a source, a silent Maya hands over to it.
              walk_subscriber_ ? "" : "stop the sender, ");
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
