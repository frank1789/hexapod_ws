/**
 * @file logger_node.cc
 * @brief Listens to the graph of the robot and writes down what happens on it.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/logger_node.h"

#include <algorithm>
#include <array>
#include <builtin_interfaces/msg/time.hpp>
#include <cstddef>
#include <exception>
#include <format>
#include <numbers>
#include <optional>
#include <sensor_msgs/msg/camera_info.hpp>
#include <set>
#include <stdexcept>
#include <utility>

#include "hexapod_logger/topic_rules.h"

namespace hexapod::logger {

namespace {

using hexapod_msgs::msg::DashboardLog;
using hexapod_msgs::msg::GaitState;
using hexapod_msgs::msg::JoypadState;
using sensor_msgs::msg::CameraInfo;
using sensor_msgs::msg::Imu;
using sensor_msgs::msg::JointState;

const std::string kBridge{"hexapod_bridge"};
const std::string kTopicServoReady{"servo_ready"};
const std::string kTopicWriteInterval{"write_interval"};
const std::string kImuType{"sensor_msgs/msg/Imu"};

/** @brief A press, or a stop followed at once by a start, must not be lost in the queue. */
constexpr int kEventDepth{50};
constexpr int kCountDepth{100};
constexpr int kFeedDepth{1};

constexpr auto kTick = std::chrono::milliseconds{100};
constexpr auto kHousekeeping = std::chrono::seconds{1};
constexpr auto kDiscovery = std::chrono::seconds{2};
constexpr auto kFeedTick = std::chrono::milliseconds{500};
/** @brief The feed is repeated: whoever joins late, or missed one, then has all of it. */
constexpr auto kFeedRepeat = std::chrono::seconds{2};
constexpr int kProblemRepeatMs{60000};

constexpr std::uintmax_t kMegabyte{1'000'000};
constexpr double kDegreesPerRadian{180.0 / std::numbers::pi};

constexpr int kDegreeDecimals{2};
/** @brief A tenth of a millimetre, and of a milliradian. */
constexpr int kWalkDecimals{4};
constexpr int kStickDecimals{2};
constexpr int kImuDecimals{3};
constexpr double kLeastJump{0.005};

rclcpp::NodeOptions ListeningOnly(rclcpp::NodeOptions t_options) {
  t_options.append_parameter_override("start_type_description_service", false);
  return t_options.start_parameter_services(false).start_parameter_event_publisher(false).enable_rosout(false);
}

/** @brief A parameter that is a number: what it is by default, and what it may be. */
template <typename Number>
struct Setting {
  const char* name;
  Number usual;
  Number least;
  Number most;
};
using Whole = Setting<std::int64_t>;
using Real = Setting<double>;

constexpr Whole kFileMegabytes{.name = "file_mb", .usual = 20, .least = 1, .most = 1'000'000};
constexpr Whole kTotalMegabytes{.name = "total_mb", .usual = 1000, .least = 2, .most = 1'000'000};
constexpr Whole kFreeMegabytes{.name = "min_free_mb", .usual = 2000, .least = 0, .most = 1'000'000};
constexpr Whole kFileHours{.name = "file_hours", .usual = 24, .least = 1, .most = 87'600};
constexpr Whole kKeepDays{.name = "keep_days", .usual = 30, .least = 1, .most = 3650};
constexpr Whole kFeedLines{.name = "feed_lines", .usual = 100, .least = 1, .most = 500};
constexpr Whole kSilenceMs{.name = "silence_ms", .usual = 2000, .least = 100, .most = 60'000};
constexpr Whole kRosoutLines{.name = "rosout_lines_per_s", .usual = 50, .least = 1, .most = 1000};
constexpr Real kDataRate{.name = "data_rate_hz", .usual = 10.0, .least = 0.1, .most = 10.0};
constexpr Real kImuRate{.name = "imu_rate_hz", .usual = 1.0, .least = 0.0, .most = 10.0};
constexpr Real kMostKilobytes{.name = "most_topic_kb_s", .usual = 500.0, .least = 1.0, .most = 100'000.0};
constexpr Real kRepeatSeconds{.name = "data_repeat_s", .usual = 10.0, .least = 1.0, .most = 3600.0};
constexpr Real kRatesPeriod{.name = "rates_period_s", .usual = 10.0, .least = 1.0, .most = 3600.0};

template <typename Number>
Number Read(rclcpp::Node& t_node, const Setting<Number>& t_setting) {
  const auto value = t_node.declare_parameter<Number>(t_setting.name, t_setting.usual);
  if (const bool usable = value >= t_setting.least && value <= t_setting.most; !usable) {
    throw std::invalid_argument(
        std::format("{} is {}, not from {} to {}", t_setting.name, value, t_setting.least, t_setting.most));
  }
  return value;
}

std::chrono::steady_clock::duration Seconds(const double t_seconds) {
  return std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>{t_seconds});
}

LogLimits ReadLimits(rclcpp::Node& t_node) {
  const auto megabytes = [&t_node](const Whole& t_setting) {
    return static_cast<std::uintmax_t>(Read(t_node, t_setting)) * kMegabyte;
  };
  return {.file_bytes = megabytes(kFileMegabytes),
          .total_bytes = megabytes(kTotalMegabytes),
          .min_free_bytes = megabytes(kFreeMegabytes),
          .file_age = std::chrono::hours{Read(t_node, kFileHours)},
          .keep = std::chrono::days{Read(t_node, kKeepDays)}};
}

std::set<std::string, std::less<>> ReadIrregular(rclcpp::Node& t_node) {
  const auto names = t_node.declare_parameter<std::vector<std::string>>("irregular_topics", std::vector<std::string>{});
  return {names.begin(), names.end()};
}

WallTime ToWall(const builtin_interfaces::msg::Time& t_stamp) {
  return WallTime{std::chrono::duration_cast<WallTime::duration>(std::chrono::seconds{t_stamp.sec} +
                                                                 std::chrono::nanoseconds{t_stamp.nanosec})};
}

builtin_interfaces::msg::Time ToStamp(const WallTime t_time) {
  const auto since = t_time.time_since_epoch();
  const auto seconds = std::chrono::floor<std::chrono::seconds>(since);
  builtin_interfaces::msg::Time stamp;
  stamp.sec = static_cast<std::int32_t>(seconds.count());
  stamp.nanosec =
      static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(since - seconds).count());
  return stamp;
}

/** @brief The stamp of a message, unless nobody filled it in. */
std::optional<WallTime> StampOf(const std_msgs::msg::Header& t_header) {
  return t_header.stamp.sec == 0 && t_header.stamp.nanosec == 0 ? std::nullopt : std::optional{ToWall(t_header.stamp)};
}

template <typename Numbers>
Json RoundedList(const Numbers& t_values, const int t_decimals) {
  Json list = Json::array();
  for (const double value : t_values) {
    list.push_back(Rounded(value, t_decimals));
  }
  return list;
}

std::vector<double> ToDegrees(const std::vector<double>& t_radians) {
  std::vector<double> degrees(t_radians.size());
  std::ranges::transform(t_radians, degrees.begin(), [](const double t_angle) { return t_angle * kDegreesPerRadian; });
  return degrees;
}

Json PoseToJson(const JointState& t_pose, const JumpMeter::Jump& t_jump) {
  Json degrees = Json::object();
  for (std::size_t i = 0; i < std::min(t_pose.name.size(), t_pose.position.size()); ++i) {
    degrees[t_pose.name[i]] = Rounded(t_pose.position[i] * kDegreesPerRadian, kDegreeDecimals);
  }
  Json data{{"deg", std::move(degrees)}};
  if (t_jump.degrees >= kLeastJump) {
    data["jump"] = {
        {"joint", t_jump.joint}, {"deg", Rounded(t_jump.degrees, kDegreeDecimals)}, {"s", Rounded(t_jump.seconds, 3)}};
  }
  return data;
}

Json GaitToJson(const GaitState& t_gait) {
  const auto walk = [](const double t_value) { return Rounded(t_value, kWalkDecimals); };
  return {{"gait", t_gait.gait},
          {"selected", t_gait.selected},
          {"speed", walk(t_gait.speed)},
          {"step", {walk(t_gait.step_length), walk(t_gait.step_height)}},
          {"walking", t_gait.walking},
          {"frozen_by", t_gait.frozen_by},
          {"base", {walk(t_gait.base_x), walk(t_gait.base_y), walk(t_gait.base_yaw)}},
          {"body", {walk(t_gait.body_z), walk(t_gait.body_roll), walk(t_gait.body_pitch), walk(t_gait.body_yaw)}},
          {"tilt_from_joypad", t_gait.tilt_from_joypad},
          {"foot_x", RoundedList(t_gait.foot_x, kWalkDecimals)},
          {"foot_y", RoundedList(t_gait.foot_y, kWalkDecimals)},
          {"foot_z", RoundedList(t_gait.foot_z, kWalkDecimals)}};
}

/** @brief In the order of kButtons. */
Buttons ButtonsOf(const JoypadState& t_joypad) {
  return {t_joypad.cross, t_joypad.circle, t_joypad.triangle, t_joypad.square, t_joypad.l1,
          t_joypad.r1,    t_joypad.select, t_joypad.start,    t_joypad.l3,     t_joypad.playstation,
          t_joypad.r3,    t_joypad.up,     t_joypad.down,     t_joypad.left,   t_joypad.right};
}

/**
 * Without the tilt: a hand never holds still, so there would be a new line ten times a second for as long
 * as the joypad is on. What the robot makes of it is the roll and the pitch of the body in gait/state.
 */
Json JoypadToJson(const JoypadState& t_joypad) {
  const auto stick = [](const double t_value) { return Rounded(t_value, kStickDecimals); };
  Json held = Json::array();
  const Buttons buttons = ButtonsOf(t_joypad);
  for (std::size_t i = 0; i < kButtons.size(); ++i) {
    if (buttons.at(i)) {
      held.push_back(kButtons.at(i));
    }
  }
  return {{"left", {stick(t_joypad.left_x), stick(t_joypad.left_y)}},
          {"right", {stick(t_joypad.right_x), stick(t_joypad.right_y)}},
          {"l2", stick(t_joypad.l2)},
          {"r2", stick(t_joypad.r2)},
          {"held", std::move(held)}};
}

/** @brief A sensor that is not in the message is all zero there; that is no reading, so it is left out. */
Json ImuToJson(const Imu& t_imu) {
  Json data = Json::object();
  for (const auto& [name, axes] :
       {std::pair{"gyro", t_imu.angular_velocity}, std::pair{"accel", t_imu.linear_acceleration}}) {
    if (axes.x != 0.0 || axes.y != 0.0 || axes.z != 0.0) {
      data[name] = RoundedList(std::array{axes.x, axes.y, axes.z}, kImuDecimals);
    }
  }
  return data;
}

WalkReading ReadWalk(const GaitState& t_gait) {
  return {.gait = t_gait.gait,
          .selected = t_gait.selected,
          .speed = t_gait.speed,
          .step_length = t_gait.step_length,
          .step_height = t_gait.step_height,
          .walking = t_gait.walking,
          .base_x = t_gait.base_x,
          .base_y = t_gait.base_y,
          .body_at_rest =
              t_gait.body_z == 0.0 && t_gait.body_roll == 0.0 && t_gait.body_pitch == 0.0 && t_gait.body_yaw == 0.0,
          .tilt_from_joypad = t_gait.tilt_from_joypad,
          .frozen_by = t_gait.frozen_by};
}

/**
 * Best effort asks nothing of the publisher, and hears either kind. Where all of them keep their
 * last message for whoever comes later, as with /robot_description, that one is asked for: it may
 * be the only one there ever is. With the last publisher gone
 * since the topic was found, the kind that hears anybody.
 */
rclcpp::QoS QosToCount(const std::vector<rclcpp::TopicEndpointInfo>& t_publishers) {
  const bool is_kept =
      !t_publishers.empty() && std::ranges::all_of(t_publishers, [](const rclcpp::TopicEndpointInfo& t_publisher) {
        return t_publisher.qos_profile().durability() == rclcpp::DurabilityPolicy::TransientLocal;
      });
  const rclcpp::QoS qos(kCountDepth);
  return is_kept ? rclcpp::QoS(qos).reliable().transient_local() : rclcpp::QoS(qos).best_effort();
}

std::string TextOf(const rmw_gid_t& t_gid) {
  std::string text;
  for (const std::uint8_t byte : t_gid.data) {
    text += std::format("{:02x}", byte);
  }
  return text;
}

}  // namespace

LoggerNode::LoggerNode(const rclcpp::NodeOptions& t_options)
    : Node("hexapod_logger", ListeningOnly(t_options)),
      run_{FormatUtc(std::chrono::system_clock::now())},
      files_{declare_parameter<std::string>("directory", ""), ReadLimits(*this), run_},
      recent_{static_cast<std::size_t>(Read(*this, kFeedLines))},
      watch_{std::chrono::milliseconds{Read(*this, kSilenceMs)}, ReadIrregular(*this)},
      budget_{static_cast<int>(Read(*this, kRosoutLines))},
      says_info_{declare_parameter<bool>("rosout_info", true)},
      data_rate_hz_{Read(*this, kDataRate)},
      imu_rate_hz_{Read(*this, kImuRate)},
      most_kilobytes_s_{Read(*this, kMostKilobytes)},
      repeat_after_{Seconds(Read(*this, kRepeatSeconds))},
      rates_taken_{std::chrono::steady_clock::now()} {
  feed_ = create_publisher<DashboardLog>(std::string{kFeedTopic}, rclcpp::QoS(kFeedDepth));
  Listen();
  timers_.push_back(create_wall_timer(kTick, [this] {
    Tell(robot_.Tick(Now()));
    WriteData();
  }));
  timers_.push_back(create_wall_timer(kHousekeeping, [this] { KeepHouse(); }));
  timers_.push_back(create_wall_timer(kDiscovery, [this] {
    Discover();
    LookAtNodes();
  }));
  timers_.push_back(create_wall_timer(Seconds(Read(*this, kRatesPeriod)), [this] { WriteRates(); }));
  timers_.push_back(create_wall_timer(kFeedTick, [this] { SendFeed(); }));
  Tell({.what = "logger_started", .source = "logger", .text = "the log begins"});
  ReportFiles();
  RCLCPP_INFO(get_logger(), "listening; the files go to %s", get_parameter("directory").as_string().c_str());
}

LoggerNode::~LoggerNode() {
  try {
    const Moment now = Now();
    files_.Write(EncodeEvent({.what = "logger_ended", .source = "logger", .text = "the log ends"}, now.wall), now);
    files_.Flush(now);
  } catch (const std::exception& error) {
    RCLCPP_ERROR(get_logger(), "the end of the log was not written: %s", error.what());
  }
}

template <typename Message, typename Handler>
std::string LoggerNode::Hear(const std::string& t_topic, const rclcpp::QoS& t_qos, Handler t_handler) {
  // Only what graph queries know: the full name.
  const std::string name = get_node_topics_interface()->resolve_topic_name(t_topic);
  TopicWatch::Topic* const topic = &watch_.Add(name, std::chrono::steady_clock::now());
  subscriptions_[name] = create_subscription<Message>(
      name, t_qos,
      [this, topic, handler = std::move(t_handler)](const Message& t_message, const rclcpp::MessageInfo& t_info) {
        const Moment now = Now();
        // The size of a message that was taken apart already is not known, so it stays 0.
        if (const auto back = watch_.Mark(*topic, 0, now.steady)) {
          Tell(*back);
        }
        handler(t_message, t_info, now);
      });
  return name;
}

LoggerNode::Channel& LoggerNode::AddChannel(const std::string& t_topic, const double t_rate_hz,
                                            std::function<Json(const Sampler::Heard&, bool&)> t_encode) {
  // Half a tick less, so that a timer that comes a moment early does not make it wait for the next.
  const auto period = Seconds(1.0 / t_rate_hz) - (kTick / 2);
  return channels_
      .emplace(t_topic,
               Channel{.topic = t_topic, .sampler = Sampler{period, repeat_after_}, .encode = std::move(t_encode)})
      .first->second;
}

void LoggerNode::Listen() {
  using rclcpp::MessageInfo;
  const rclcpp::QoS events(kEventDepth);

  Hear<rcl_interfaces::msg::Log>("/rosout", rclcpp::RosoutQoS(),
                                 [this](const rcl_interfaces::msg::Log& t_message, const MessageInfo& /*info*/,
                                        const Moment& /*now*/) { OnSaid(t_message); });

  Channel& motion =
      AddChannel(get_node_topics_interface()->resolve_topic_name("motion_enabled"), data_rate_hz_,
                 [this](const Sampler::Heard& /*heard*/, bool& /*must*/) { return Json{{"armed", armed_}}; });
  parts_[Hear<std_msgs::msg::Bool>(
      "motion_enabled", events,
      [this, &motion](const std_msgs::msg::Bool& t_message, const MessageInfo& /*info*/, const Moment& t_now) {
        Tell(robot_.OnMotion(t_message.data, t_now));
        armed_ = t_message.data;
        motion.sampler.Note(t_now);
      })] = RobotEvents::Part::kMotion;

  parts_[Hear<std_msgs::msg::String>("pose_source", events,
                                     [this](const std_msgs::msg::String& t_message, const MessageInfo& /*info*/,
                                            const Moment& /*now*/) { Tell(robot_.OnPoseSource(t_message.data)); })] =
      RobotEvents::Part::kPoseSource;

  parts_[Hear<std_msgs::msg::Bool>(kTopicServoReady, events,
                                   [this](const std_msgs::msg::Bool& t_message, const MessageInfo& /*info*/,
                                          const Moment& /*now*/) { Tell(robot_.OnServoReady(t_message.data)); })] =
      RobotEvents::Part::kServoReady;

  Channel& gait = AddChannel(get_node_topics_interface()->resolve_topic_name("gait/state"), data_rate_hz_,
                             [this](const Sampler::Heard& /*heard*/, bool& /*must*/) { return GaitToJson(gait_); });
  parts_[Hear<GaitState>("gait/state", events,
                         [this, &gait](const GaitState& t_message, const MessageInfo& /*info*/, const Moment& t_now) {
                           OnGait(t_message, t_now);
                           gait.sampler.Note(t_now);
                         })] = RobotEvents::Part::kWalk;

  Channel& joypad =
      AddChannel(get_node_topics_interface()->resolve_topic_name("joypad/state"), data_rate_hz_,
                 [this](const Sampler::Heard& /*heard*/, bool& /*must*/) { return JoypadToJson(joypad_); });
  parts_[Hear<JoypadState>(
      "joypad/state", events,
      [this, &joypad](const JoypadState& t_message, const MessageInfo& /*info*/, const Moment& t_now) {
        OnJoypad(t_message, t_now);
        joypad.sampler.Note(t_now);
      })] = RobotEvents::Part::kJoypad;

  Channel& pose = AddChannel(get_node_topics_interface()->resolve_topic_name("joint_command"), data_rate_hz_,
                             [this](const Sampler::Heard& /*heard*/, bool& t_must) {
                               const auto jump = jumps_.Take();
                               // One that was undone before this moment leaves the same pose behind.
                               t_must = jump.degrees >= kLeastJump;
                               return PoseToJson(pose_, jump);
                             });
  pose_topic_ = pose.topic;
  Hear<JointState>("joint_command", events,
                   [this, &pose](const JointState& t_message, const MessageInfo& /*info*/, const Moment& t_now) {
                     jumps_.Update(t_message.name, ToDegrees(t_message.position), t_now.steady);
                     pose_ = t_message;
                     pose.sampler.Note(t_now, StampOf(t_message.header));
                   });

  if (const auto camera = declare_parameter<std::string>("camera_info_topic", ""); !camera.empty()) {
    ListenToCamera(camera);
  }
}

void LoggerNode::ListenToCamera(const std::string& t_topic) {
  Hear<CameraInfo>(t_topic, rclcpp::SensorDataQoS(),
                   [this](const CameraInfo& /*message*/, const rclcpp::MessageInfo& t_info, const Moment& /*now*/) {
                     Tell(robot_.OnCameraPublisher(TextOf(t_info.get_rmw_message_info().publisher_gid)));
                   });
}

void LoggerNode::ListenToImu(const std::string& t_topic) {
  Imu& newest = imus_[t_topic];
  Channel& channel = AddChannel(
      t_topic, imu_rate_hz_, [&newest](const Sampler::Heard& /*heard*/, bool& /*must*/) { return ImuToJson(newest); });
  Hear<Imu>(t_topic, rclcpp::SensorDataQoS(),
            [&newest, &channel](const Imu& t_message, const rclcpp::MessageInfo& /*info*/, const Moment& t_now) {
              newest = t_message;
              channel.sampler.Note(t_now, StampOf(t_message.header));
            });
}

void LoggerNode::Discover() {
  Json counted = Json::array();
  Json not_counted = Json::object();
  for (const auto& [topic, types] : get_topic_names_and_types()) {
    if (types.empty() || subscriptions_.contains(topic) || not_counted_.contains(topic)) {
      continue;
    }
    // A topic somebody only waits for has nothing to count yet.
    if (count_publishers(topic) == 0) {
      continue;
    }
    if (const std::string why = Count(topic, types.front()); why.empty()) {
      counted.push_back(topic);
    } else {
      not_counted_[topic] = why;
      not_counted[topic] = why;
    }
  }
  if (counted.empty() && not_counted.empty()) {
    return;
  }
  Tell({.what = "topics_found",
        .source = "topics",
        .text = std::format("{} more topics are counted, {} are not", counted.size(), not_counted.size()),
        .data = {{"counted", counted}, {"not_counted", not_counted}}});
}

std::string LoggerNode::Count(const std::string& t_topic, const std::string& t_type) {
  if (const auto why = WhyNotCounted(t_topic, t_type)) {
    return std::string{*why};
  }
  if (t_type == kImuType) {
    if (imu_rate_hz_ == 0.0) {
      return "switched off with imu_rate_hz";
    }
    ListenToImu(t_topic);
    return "";
  }
  TopicWatch::Topic* const topic = &watch_.Add(t_topic, std::chrono::steady_clock::now());
  try {
    subscriptions_[t_topic] = create_generic_subscription(
        t_topic, t_type, QosToCount(get_publishers_info_by_topic(t_topic)),
        [this, topic](const std::shared_ptr<const rclcpp::SerializedMessage>& t_message) {
          if (const auto back = watch_.Mark(*topic, t_message->size(), std::chrono::steady_clock::now())) {
            Tell(*back);
          }
        });
  } catch (const std::exception& error) {
    subscriptions_.erase(t_topic);
    watch_.Remove(t_topic);
    return std::format("this machine cannot read {}: {}", t_type, error.what());
  }
  return "";
}

void LoggerNode::LookAtNodes() {
  std::set<std::string> nodes;
  for (const std::string& name : get_node_names()) {
    // Those of the command line tools begin with an underscore, and come and go.
    if (name != get_fully_qualified_name() && !name.substr(name.find_last_of('/') + 1).starts_with('_')) {
      nodes.insert(name);
    }
  }
  Tell(robot_.SeeNodes(nodes));
  // As ServoPresence of the bridge looks for one.
  Tell(robot_.SeeServoNode(count_publishers(kTopicServoReady) > 0 || count_subscribers(kTopicWriteInterval) > 0));
}

void LoggerNode::OnSaid(const rcl_interfaces::msg::Log& t_message) {
  const Moment now = Now();
  const Level level = LevelOf(t_message.level);
  if (level < (says_info_ ? Level::kInfo : Level::kWarn)) {
    return;
  }
  if (budget_.Pass(t_message.name, now.steady)) {
    files_.Write(EncodeSaid({.level = level,
                             .node = t_message.name,
                             .text = t_message.msg,
                             .file = t_message.file,
                             .line = t_message.line,
                             .stamp = ToWall(t_message.stamp)},
                            now.wall),
                 now);
    recent_.Add({.level = level, .source = t_message.name, .text = t_message.msg, .at = now.wall});
  }
  if (t_message.name == kBridge) {
    Tell(robot_.OnBridgeSaid(t_message.msg, now));
  }
}

void LoggerNode::OnGait(const GaitState& t_message, const Moment& t_now) {
  gait_ = t_message;
  Tell(robot_.OnWalk(ReadWalk(t_message), t_now));
}

void LoggerNode::OnJoypad(const JoypadState& t_message, const Moment& t_now) {
  joypad_ = t_message;
  Tell(robot_.OnButtons(ButtonsOf(t_message), t_now));
}

void LoggerNode::WriteData() {
  const Moment now = Now();
  for (auto& [topic, channel] : channels_) {
    const auto heard = channel.sampler.Due(now.steady);
    if (!heard) {
      continue;
    }
    bool must = false;
    Json data = channel.encode(*heard, must);
    if (channel.sampler.Keep(Dump(data), must, now.steady)) {
      data["messages"] = heard->messages;
      files_.Write(EncodeData(topic, data, heard->stamp, heard->at), now);
    }
  }
}

void LoggerNode::WriteRates() {
  const Moment now = Now();
  const double period_s = std::chrono::duration<double>{now.steady - rates_taken_}.count();
  rates_taken_ = now.steady;
  const std::vector<TopicRate> rates = watch_.TakeRates(now.steady);
  files_.Write(EncodeRates(rates, period_s, robot_.State(), now.wall), now);
  for (const TopicRate& rate : rates) {
    if (rate.kilobytes_s <= most_kilobytes_s_) {
      continue;
    }
    // The subscription first: it holds a pointer into the watch.
    subscriptions_.erase(rate.topic);
    watch_.Remove(rate.topic);
    not_counted_[rate.topic] = "too heavy";
    Tell({.level = Level::kWarn,
          .what = "topic_dropped",
          .source = "topics",
          .text =
              std::format("{} brings {:.0f} kB a second, too much to go on counting it", rate.topic, rate.kilobytes_s),
          .data = {{"topic", rate.topic}, {"kb_s", Rounded(rate.kilobytes_s, 1)}}});
  }
}

void LoggerNode::KeepHouse() {
  const Moment now = Now();
  for (Event& event : watch_.Check(now.steady)) {
    const auto topic = event.data.at("topic").get<std::string>();
    // Nobody sends a pose to a robot that is stopped.
    if (topic == pose_topic_ && !robot_.armed().value_or(false)) {
      event.level = Level::kInfo;
    }
    Tell(event);
    ForgetWhatFellSilent(topic);
  }
  Tell(budget_.TakeLeftOut(now.steady));
  files_.Flush(now);
  ReportFiles();
}

void LoggerNode::ForgetWhatFellSilent(const std::string_view t_topic) {
  if (const auto part = parts_.find(t_topic); part != parts_.end()) {
    robot_.Forget(part->second);
  }
}

void LoggerNode::ReportFiles() {
  const std::string& problem = files_.problem();
  if (problem.empty() && !reported_problem_.empty()) {
    RCLCPP_WARN(get_logger(), "the log is written again, to %s; %lu lines were lost so far", files_.file().c_str(),
                static_cast<unsigned long>(files_.lost()));
  } else if (!problem.empty() && problem != reported_problem_) {
    RCLCPP_ERROR(get_logger(), "THE LOG IS NOT WRITTEN: %s", problem.c_str());
  } else if (!problem.empty()) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kProblemRepeatMs, "THE LOG IS NOT WRITTEN: %s, %lu lines lost",
                          problem.c_str(), static_cast<unsigned long>(files_.lost()));
  }
  reported_problem_ = problem;
}

void LoggerNode::Tell(const Event& t_event) {
  const Moment now = Now();
  files_.Write(EncodeEvent(t_event, now.wall), now);
  recent_.Add(
      {.level = t_event.level, .source = t_event.source, .text = t_event.text, .at = t_event.at.value_or(now.wall)});
}

void LoggerNode::Tell(const std::vector<Event>& t_events) {
  for (const Event& event : t_events) {
    Tell(event);
  }
}

void LoggerNode::SendFeed() {
  const auto now = std::chrono::steady_clock::now();
  if (feed_->get_subscription_count() == 0) {
    sent_at_ = {};
    return;
  }
  const bool is_new = recent_.next() != sent_next_ || files_.problem() != sent_problem_;
  if (!is_new && now - sent_at_ < kFeedRepeat) {
    return;
  }
  sent_next_ = recent_.next();
  sent_problem_ = files_.problem();
  sent_at_ = now;
  DashboardLog message;
  message.run = run_;
  message.first = recent_.first();
  message.file = files_.file();
  message.problem = files_.problem();
  for (const RecentLine& line : recent_.lines()) {
    message.stamp.push_back(ToStamp(line.at));
    message.level.push_back(static_cast<std::uint8_t>(line.level));
    message.source.push_back(line.source);
    message.text.push_back(line.text);
  }
  feed_->publish(message);
}

}  // namespace hexapod::logger
