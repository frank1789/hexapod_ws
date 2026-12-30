/**
 * @file bridge_node.h
 * @author Francesco Argentieri (francesco.argentieri89@gmail.com)
 * @brief ROS 2 node receiving poses over ZeroMQ and deciding whether they may move the robot.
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

#ifndef HEXAPOD_BRIDGE_BRIDGE_NODE_H_
#define HEXAPOD_BRIDGE_BRIDGE_NODE_H_

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/joint_state.hpp>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_msgs/msg/u_int32.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <string>
#include <string_view>
#include <vector>
#include <zmq.hpp>

#include "hexapod_bridge/motion_gate.h"
#include "hexapod_bridge/pose_sources.h"
#include "hexapod_bridge/servo_presence.h"
#include "hexapod_msgs/msg/arm_ticket.hpp"
#include "hexapod_msgs/msg/gait_settings.hpp"
#include "hexapod_msgs/msg/gait_state.hpp"
#include "hexapod_msgs/msg/joypad_state.hpp"
#include "hexapod_msgs/srv/arm_with_ticket.hpp"

namespace hexapod::bridge {

/**
 * @brief Brings animation poses into the ROS graph, behind a motion gate.
 *
 * ```
 *   Maya / Blender ──ZeroMQ──▶ BridgeNode ──sensor_msgs/JointState──▶ servos
 *                                  ▲
 *   walk ──gait/joint_angles───────┤   (only with walk_from_gait)
 *   joypad ──hexapod_msgs──────────┤   (start arms, playstation stops)
 *                                  └──ZeroMQ──▶ Maya / Blender
 * ```
 *
 * Poses are forwarded only while the @ref MotionGate is armed. The decision is
 * published on `motion_enabled`, on every change and every 100 ms, so the servo
 * node also stops when this node dies.
 *
 * With `walk_from_gait` the walk is a second source of poses: @ref PoseSources
 * chooses, Maya first. A change of source does not stop an armed robot. The one
 * followed is on `pose_source`.
 *
 * A pose made with a worked-out mapping is dropped unless @ref ServoPresence is sure that the robot
 * has no servo node: it is for the 3D robot alone. The walk on its socket says what that knows.
 *
 * `~/arm` is for a person beside the robot. Whatever arms it over a network calls
 * `~/arm_with_ticket`, with the newest ticket of `~/arm_ticket`, so that a request
 * which arrives after a stop is refused; see @ref ArmTickets.
 *
 * The joypad also travels the other way, on a second socket, so that it can
 * move the rig. That socket is optional and never blocks. The walk goes out on
 * a third one, and changes to it arrive on a fourth. None of these moves a
 * servo: only the poses do.
 *
 * The socket is polled from a ROS timer rather than a thread of its own, so
 * everything the node does happens on the executor and no locking is needed.
 *
 * The socket is opened with `ZMQ_CONFLATE`, which keeps only the most recent
 * message. That is not a tuning choice: a stalled link must not build a queue
 * of stale poses that the robot then replays at full rate. A late pose is
 * dropped in favour of the current one.
 *
 * Angles arrive in degrees, which is the unit the robot is configured in, and
 * are published in radians, which is what `sensor_msgs/msg/JointState` is
 * defined in. The conversion happens here, once.
 *
 * A malformed payload is logged and dropped, not thrown: this input crosses a
 * network, and a node that dies on a bad packet is a node an unrelated program
 * can switch the robot off with. Every rejection is counted and reported.
 */
class BridgeNode : public rclcpp::Node {
 public:
  /**
   * @brief Construct the node, open the socket and start polling.
   *
   * @throws std::invalid_argument if a parameter is out of range.
   * @throws zmq::error_t if the endpoint cannot be opened.
   */
  BridgeNode();

  /** @brief Close the socket and the context. */
  ~BridgeNode() override;

  BridgeNode(const BridgeNode&) = delete;
  BridgeNode& operator=(const BridgeNode&) = delete;
  BridgeNode(BridgeNode&&) = delete;
  BridgeNode& operator=(BridgeNode&&) = delete;

  /** @brief Number of payloads rejected by the format check so far. */
  [[nodiscard]] std::uint64_t RejectedCount() const noexcept;

  /** @brief Number of poses forwarded to the servos so far. */
  [[nodiscard]] std::uint64_t ForwardedCount() const noexcept;

 private:
  /** @brief Read and validate every node parameter. */
  void DeclareParameters();

  /** @brief Open the ZeroMQ socket and bind or connect it. */
  void OpenSocket();

  /** @brief Bind a socket that sends only the newest message, unless it is disabled. */
  void OpenPublisher(zmq::socket_t* t_socket, const std::string& t_endpoint, const char* t_what);

  /** @brief Bind the socket that takes changes to the walk, unless it is disabled. */
  void OpenGaitSettingsSocket();

  /** @brief Read the socket, then check everything the gate depends on. */
  void PollSocket();

  /** @brief Drain whatever the socket holds and publish the newest pose. */
  void DrainSocket();

  /** @brief Decode one payload and publish it, or count it as rejected. */
  void HandlePayload(std::string_view t_payload);

  /** @brief Look for a servo node on the graph, and say what is known of it. */
  [[nodiscard]] Servos LookForServos();

  /** @brief Take in a pose of the walk, or say why it is none. */
  void OnWalkAngles(const sensor_msgs::msg::JointState& t_message);

  /** @brief Tell the gate and the choice of the source of a valid pose; whether it is to move the robot. */
  [[nodiscard]] bool TakePose(PoseSource t_source);

  /** @brief The one place that publishes `joint_command`. */
  void PublishPose(std::vector<std::string> t_names, std::vector<double> t_radians,
                   std::optional<std::uint32_t> t_write_interval_ms);

  /** @brief Log and publish another source, if it changed. */
  void ReportSource();

  /** @brief Apply the two buttons that matter, then pass the state on. */
  void OnJoypadState(const hexapod_msgs::msg::JoypadState& t_message);

  /** @brief Send the complete joypad state to the animation package. */
  void SendJoypadState(const hexapod_msgs::msg::JoypadState& t_message);

  /** @brief Send the walk to the animation package. */
  void SendGaitState(const hexapod_msgs::msg::GaitState& t_message);

  /** @brief Pass the newest change to the walk on to the gait node. */
  void DrainGaitSettings();

  /** @brief Take in whether the servo node would obey. */
  void OnServoReady(const std_msgs::msg::Bool& t_message);

  /** @brief Ask the gate to open, and report the answer. */
  void HandleArm(std_srvs::srv::Trigger::Response& t_response);

  /** @brief The same for a request that crossed the network. */
  void HandleArmWithTicket(std::uint64_t t_ticket, hexapod_msgs::srv::ArmWithTicket::Response& t_response);

  /** @brief Close the gate on request. */
  void HandleStop(std_srvs::srv::Trigger::Response& t_response);

  /** @brief Log and publish an attempt to arm. */
  void ReportArm(MotionGate::Refusal t_refusal);

  /** @brief Log and publish that the gate closed, if it did. */
  void ReportStop(MotionGate::StopCause t_cause);

  /** @brief Tell the servo node whether it may move, and whoever may arm the ticket for it. */
  void PublishMotionEnabled();

  /** @brief Say so when the joypad, and STOP with it, is gone while armed. */
  void WatchJoypad(MotionGate::TimePoint t_now);

  /** @brief Pass on the update interval of a pose, when it changes. */
  void ForwardWriteInterval(std::optional<std::uint32_t> t_requested_ms);

  zmq::context_t context_;             /**< One I/O context for the node. */
  zmq::socket_t socket_;               /**< Subscriber carrying the pose stream. */
  zmq::socket_t joypad_socket_;        /**< Publisher carrying the joypad; closed when disabled. */
  zmq::socket_t gait_socket_;          /**< Publisher carrying the walk; closed when disabled. */
  zmq::socket_t gait_settings_socket_; /**< Subscriber for changes to the walk; closed when disabled. */

  std::optional<MotionGate> gate_;      /**< Built once the timeout is known. */
  std::optional<PoseSources> sources_;  /**< The same. */
  std::optional<ServoPresence> servos_; /**< Built once it is known how the robot was started. */

  rclcpp::Publisher<sensor_msgs::msg::JointState>::SharedPtr joint_publisher_;
  rclcpp::Publisher<std_msgs::msg::Bool>::SharedPtr enabled_publisher_;
  rclcpp::Publisher<std_msgs::msg::UInt32>::SharedPtr interval_publisher_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr source_publisher_;
  rclcpp::Subscription<std_msgs::msg::Bool>::SharedPtr servo_subscriber_;
  rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr arm_service_;
  rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr stop_service_;
  rclcpp::Service<hexapod_msgs::srv::ArmWithTicket>::SharedPtr ticket_arm_service_;
  rclcpp::Publisher<hexapod_msgs::msg::ArmTicket>::SharedPtr ticket_publisher_;
  rclcpp::Subscription<hexapod_msgs::msg::JoypadState>::SharedPtr state_subscriber_;
  rclcpp::Subscription<hexapod_msgs::msg::GaitState>::SharedPtr gait_subscriber_;
  rclcpp::Subscription<sensor_msgs::msg::JointState>::SharedPtr walk_subscriber_; /**< Empty when switched off. */
  rclcpp::Publisher<hexapod_msgs::msg::GaitSettings>::SharedPtr gait_settings_publisher_;
  rclcpp::TimerBase::SharedPtr poll_timer_;
  rclcpp::TimerBase::SharedPtr enabled_timer_; /**< Repeats `motion_enabled`. */

  std::string endpoint_;        /**< ZeroMQ endpoint, for instance tcp://0.0.0.0:5556. */
  std::string joypad_endpoint_; /**< Where the joypad is published; empty disables it. */
  std::string output_topic_;    /**< Topic the decoded poses are published on. */

  std::uint32_t ticket_ms_{0}; /**< How long a ticket is worth something at most. */

  std::uint64_t rejected_{0};      /**< Payloads refused by the format check. */
  std::uint64_t forwarded_{0};     /**< Poses passed on to the servos. */
  std::uint64_t last_sequence_{0}; /**< Last sender counter seen, for gap reporting. */

  std::uint64_t joypad_sequence_{0}; /**< Counter of the joypad messages sent. */
  std::uint64_t gait_sequence_{0};   /**< Counter of the walk messages sent. */

  std::optional<MotionGate::TimePoint> last_joypad_; /**< Last joypad state; empty until one arrives. */
  std::uint32_t write_interval_ms_{0};               /**< Last interval passed on; zero asks for none. */

  PoseSource reported_source_{PoseSource::kNone}; /**< The one last logged and published. */

  bool bind_{true};           /**< Bind the endpoint rather than connect to it. */
  bool seen_sequence_{false}; /**< Whether last_sequence_ holds anything yet. */
  bool joypad_missed_{false}; /**< Whether the loss of the joypad was already reported. */
};

}  // namespace hexapod::bridge

#endif  // HEXAPOD_BRIDGE_BRIDGE_NODE_H_
