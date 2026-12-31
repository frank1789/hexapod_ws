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
#include <optional>
#include <rcl_interfaces/msg/log.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/joint_state.hpp>
#include <set>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/string.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_logger/arrivals.h"
#include "hexapod_logger/jump_meter.h"
#include "hexapod_logger/line.h"
#include "hexapod_logger/line_budget.h"
#include "hexapod_logger/log_files.h"
#include "hexapod_logger/recent_lines.h"
#include "hexapod_logger/robot_events.h"
#include "hexapod_logger/sampler.h"
#include "hexapod_logger/topic_watch.h"
#include "hexapod_logger/trouble.h"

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
    std::function<Json(Sampler::Heard& t_heard, bool& t_must)> encode;
    Trouble trouble;
  };

  /** @brief A topic, and how to fetch what came on it. */
  struct Listener {
    rclcpp::SubscriptionBase::SharedPtr subscription;
    std::string type;
    TopicWatch::Topic* topic{};
    std::function<void()> fetch{};
    Trouble trouble;
    /** @brief Every message of it is read: that one was missed is an event. */
    bool is_read{};
    /** @brief Whoever offers it sends something: that nothing was ever heard is an event. */
    bool must_speak{};
    /** @brief Why it may never be heard all the same, with nothing wrong. */
    std::string usual_silence{};
    /** @brief The mismatches there were at the last look, so that each is told once. */
    std::set<std::string> told_mismatches{};
  };

  /** @brief What to do with a message that was not taken apart. It may take the bytes away. */
  using OnBytes = std::function<void(rclcpp::SerializedMessage&, const rclcpp::MessageInfo&, const Moment&)>;

  void Listen();
  void ListenToCameras(const std::vector<std::string>& t_topics);
  void ListenToImu(const std::string& t_topic);

  /**
   * @brief Take what came since the last time out of the queues of all topics, in the order it came.
   *
   * No message wakes the node: for each of 700 a second that costs more than all it does with them.
   * The queues hold what comes meanwhile, and each message has the time it came at.
   */
  void Fetch();
  /** @brief Count a message that was just taken, and say when it came. */
  Moment Note(TopicWatch::Topic& t_topic, std::size_t t_bytes, const rclcpp::MessageInfo& t_info, const Moment& t_now);
  /** @brief A topic that cannot be read must not end the log of the others. */
  void TellFailure(const std::string& t_topic, const std::string& t_problem, Trouble& t_trouble);

  /**
   * @brief Whether what is listened to can be heard: rclcpp tells it only to who waits in an executor.
   *
   * Asks the graph for the publishers of each topic, for one that offers less than is asked for or
   * another type, and for a topic that is needed, is offered, and was never heard.
   */
  void LookAtPublishers();
  void WarnOfUnknownSettings();
  /** @brief For a subscription that no executor waits for. */
  [[nodiscard]] rclcpp::SubscriptionOptions Unattended() const;

  /** @brief A subscription that also counts, for a topic of which every message is read. */
  template <typename Message, typename Handler>
  std::string Hear(const std::string& t_topic, const rclcpp::QoS& t_qos, Handler t_handler);

  /** @brief A subscription that counts, and leaves the messages as the bytes they came in. */
  void HearBytes(const std::string& t_topic, const std::string& t_type, const rclcpp::QoS& t_qos,
                 OnBytes t_handler = nullptr);

  Channel& AddChannel(const std::string& t_topic, double t_rate_hz,
                      std::function<Json(Sampler::Heard&, bool&)> t_encode);

  void Discover();
  /** @brief Listen to a topic to count it; the reason when that cannot be. */
  std::string Count(const std::string& t_topic, const std::string& t_type);
  void LookAtNodes();

  void OnSaid(const rcl_interfaces::msg::Log& t_message, const Moment& t_now);
  void OnGait(const hexapod_msgs::msg::GaitState& t_message, const Moment& t_now);
  void OnJoypad(const hexapod_msgs::msg::JoypadState& t_message, const Moment& t_now);

  void WriteData();
  void WriteRates();
  void KeepHouse();
  void SendFeed();

  void Tell(const Event& t_event);
  /** @brief In the log of the container as well: something about the logger itself has to be put right. */
  void TellAloud(const Event& t_event);
  /** @brief What the messages say happened when they came, not when they were fetched. */
  void Tell(std::vector<Event> t_events, std::optional<WallTime> t_heard = std::nullopt);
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
  /** @brief The newest message of each, taken apart only when it is written. */
  std::map<std::string, rclcpp::SerializedMessage> imus_;
  std::map<std::string, Channel> channels_;

  rclcpp::CallbackGroup::SharedPtr unattended_;
  std::map<std::string, Listener, std::less<>> listeners_;
  SteadyTime fetched_at_;
  Arrivals arrivals_;
  rclcpp::SerializedMessage bytes_;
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
