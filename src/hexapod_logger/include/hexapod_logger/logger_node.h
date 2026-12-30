/**
 * @file logger_node.h
 * @brief Listens to the graph of the robot and writes down what happens on it.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_LOGGER_NODE_H_
#define HEXAPOD_LOGGER_LOGGER_NODE_H_

#include <cstdint>
#include <functional>
#include <hexapod_msgs/msg/dashboard_log.hpp>
#include <hexapod_msgs/msg/gait_state.hpp>
#include <hexapod_msgs/msg/joypad_state.hpp>
#include <map>
#include <memory>
#include <rcl_interfaces/msg/log.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/imu.hpp>
#include <sensor_msgs/msg/joint_state.hpp>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/string.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_logger/jump_meter.h"
#include "hexapod_logger/line.h"
#include "hexapod_logger/line_budget.h"
#include "hexapod_logger/log_files.h"
#include "hexapod_logger/recent_lines.h"
#include "hexapod_logger/robot_events.h"
#include "hexapod_logger/sampler.h"
#include "hexapod_logger/topic_watch.h"

namespace hexapod::logger {

/**
 * @brief The memory of the robot.
 *
 * ```
 * /rosout of every node                 -> what they say
 * motion_enabled, pose_source, servo_ready, gait/state,
 * joypad/state, the graph itself        -> events: what changed
 * joint_command, gait/state, joypad/state,
 * motion_enabled, the IMU               -> the data, a few times a second
 * every other topic it may listen to    -> how often it comes, and its silences
 * ```
 *
 * All of it goes to the files, the first two to `dashboard/log` as well, for the panel of the viewer.
 *
 * **It listens and does nothing else.** `dashboard/log` is the only thing it offers the graph:
 * no other topic, no service, no client, not even its own `/rosout`. See WhyNotCounted() for what
 * it must not even listen to.
 */
class LoggerNode : public rclcpp::Node {
 public:
  /** @throws std::invalid_argument if a parameter is out of range */
  explicit LoggerNode(const rclcpp::NodeOptions& t_options = rclcpp::NodeOptions());
  ~LoggerNode() override;

  LoggerNode(const LoggerNode&) = delete;
  LoggerNode& operator=(const LoggerNode&) = delete;
  LoggerNode(LoggerNode&&) = delete;
  LoggerNode& operator=(LoggerNode&&) = delete;

 private:
  /** @brief A topic whose content is written, and how to put its newest message into JSON. */
  struct Channel {
    std::string topic;
    Sampler sampler;
    /** @brief Gives the fields, and says in the flag when they must be written though they are the same. */
    std::function<Json(const Sampler::Heard& t_heard, bool& t_must)> encode;
  };

  void Listen();
  void ListenToCamera(const std::string& t_topic);
  void ListenToImu(const std::string& t_topic);

  /** @brief A subscription that also counts, for a topic whose content is needed. */
  template <typename Message, typename Handler>
  std::string Hear(const std::string& t_topic, const rclcpp::QoS& t_qos, Handler t_handler);

  Channel& AddChannel(const std::string& t_topic, double t_rate_hz,
                      std::function<Json(const Sampler::Heard&, bool&)> t_encode);

  void Discover();
  /** @brief Listen to a topic to count it; the reason when that cannot be. */
  std::string Count(const std::string& t_topic, const std::string& t_type);
  void LookAtNodes();

  void OnSaid(const rcl_interfaces::msg::Log& t_message);
  void OnGait(const hexapod_msgs::msg::GaitState& t_message, const Moment& t_now);
  void OnJoypad(const hexapod_msgs::msg::JoypadState& t_message, const Moment& t_now);

  void WriteData();
  void WriteRates();
  void KeepHouse();
  void SendFeed();

  void Tell(const Event& t_event);
  void Tell(const std::vector<Event>& t_events);
  void ForgetWhatFellSilent(std::string_view t_topic);
  void ReportFiles();

  /** @brief By its resolved name, which topic is which part of the robot. */
  std::map<std::string, RobotEvents::Part, std::less<>> parts_;

  std::string pose_topic_;

  std::string run_;
  LogFiles files_;
  RecentLines recent_;
  RobotEvents robot_;
  TopicWatch watch_;
  LineBudget budget_;
  JumpMeter jumps_;

  bool says_info_{};
  double data_rate_hz_{};
  double imu_rate_hz_{};
  double most_kilobytes_s_{};
  std::chrono::steady_clock::duration repeat_after_{};
  SteadyTime rates_taken_;

  sensor_msgs::msg::JointState pose_;
  hexapod_msgs::msg::GaitState gait_;
  hexapod_msgs::msg::JoypadState joypad_;
  bool armed_{};
  std::map<std::string, sensor_msgs::msg::Imu> imus_;
  std::map<std::string, Channel> channels_;

  std::map<std::string, rclcpp::SubscriptionBase::SharedPtr, std::less<>> subscriptions_;
  /** @brief The topics that were seen and are not listened to, each told once. */
  std::map<std::string, std::string, std::less<>> not_counted_;

  std::string reported_problem_;
  std::uint64_t sent_next_{};
  std::string sent_problem_;
  SteadyTime sent_at_{};

  rclcpp::Publisher<hexapod_msgs::msg::DashboardLog>::SharedPtr feed_;
  std::vector<rclcpp::TimerBase::SharedPtr> timers_;
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_LOGGER_NODE_H_
