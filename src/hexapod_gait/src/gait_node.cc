/**
 * @file gait_node.cc
 * @brief Walks with the joypad and publishes the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/gait_node.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "configuration_loader.h"
#include "hexapod_gait/walk_reach.h"
#include "hexapod_model/joint_map.h"
#include "hexapod_model/walk_pose.h"

namespace hexapod::gait {

namespace {

const std::string kTopicJoypad{"joypad/state"};
const std::string kTopicSettings{"gait/settings"};
const std::string kTopicMotion{"motion_enabled"};
const std::string kTopicSource{"pose_source"};
const std::string kTopicState{"gait/state"};
const std::string kTopicDefaults{"gait/defaults"};

/** @brief As `pose_source` of the bridge names the walk. */
const std::string kWalkSource{"walk"};

/** @brief A press must not be dropped under load. */
constexpr int kInputDepth{10};

/** @brief Only the newest state matters. */
constexpr int kStateDepth{1};

/** @brief A sender repeats what it asks: the refusal is logged once in this many milliseconds. */
constexpr int kLogThrottleMs{5000};

/** @brief They never change, so they are repeated only for whoever begins to listen later. */
constexpr auto kDefaultsPeriod = std::chrono::seconds(1);

constexpr std::int64_t kDefaultJoypadTimeoutMs{500};
constexpr double kDefaultRateHz{50.0};
constexpr double kFastestRateHz{1000.0};
constexpr double kRadiansPerDegree{std::numbers::pi / 180.0};

std::string LegName(const std::size_t t_leg) { return std::string{kLegNames.at(t_leg)}; }

}  // namespace

GaitNode::GaitNode(const rclcpp::NodeOptions& t_options)
    : rclcpp::Node("hexapod_gait", t_options),
      settings_{ReadWalkSettings()},
      walk_{GaitEngine{settings_}, ReadBodyMoves()},
      joypad_{declare_parameter<double>("dead_zone"), declare_parameter<double>("stick_curve")} {
  const auto name = declare_parameter<std::string>("gait", std::string{kDefaultGait});
  const auto gait = FindGait(name);
  if (!gait) {
    throw std::invalid_argument("unknown gait: " + name);
  }
  walk_.Select(*gait);
  defaults_ = SettingsInUse();

  const auto timeout_ms = declare_parameter<std::int64_t>("joypad_timeout_ms", kDefaultJoypadTimeoutMs);
  if (timeout_ms <= 0) {
    throw std::invalid_argument("joypad_timeout_ms must be above zero");
  }
  joypad_timeout_ = std::chrono::milliseconds{timeout_ms};

  const auto rate_hz = declare_parameter<double>("rate_hz", kDefaultRateHz);
  if (const bool usable = rate_hz > 0.0 && rate_hz <= kFastestRateHz; !usable) {
    throw std::invalid_argument("rate_hz must be above 0 and at most 1000");
  }

  state_publisher_ = create_publisher<hexapod_msgs::msg::GaitState>(kTopicState, rclcpp::QoS(kStateDepth));
  defaults_publisher_ = create_publisher<hexapod_msgs::msg::GaitSettings>(kTopicDefaults, rclcpp::QoS(kStateDepth));
  joypad_subscriber_ = create_subscription<hexapod_msgs::msg::JoypadState>(
      kTopicJoypad, rclcpp::QoS(kInputDepth),
      [this](const hexapod_msgs::msg::JoypadState& t_message) { OnJoypad(t_message); });
  settings_subscriber_ = create_subscription<hexapod_msgs::msg::GaitSettings>(
      kTopicSettings, rclcpp::QoS(kInputDepth),
      [this](const hexapod_msgs::msg::GaitSettings& t_message) { OnSettings(t_message); });
  motion_subscriber_ = create_subscription<std_msgs::msg::Bool>(kTopicMotion, rclcpp::QoS(kInputDepth),
                                                                [this](const std_msgs::msg::Bool& t_message) {
                                                                  const auto now = Clock::now();
                                                                  armed_ = {.is_so = t_message.data, .at = now};
                                                                  CheckTheBridge(now);
                                                                });
  source_subscriber_ = create_subscription<std_msgs::msg::String>(
      kTopicSource, rclcpp::QoS(kInputDepth), [this](const std_msgs::msg::String& t_message) {
        const auto now = Clock::now();
        follows_the_walk_ = {.is_so = t_message.data == kWalkSource, .at = now};
        CheckTheBridge(now);
      });
  timer_ = create_wall_timer(std::chrono::duration<double>{1.0 / rate_hz}, [this]() { Tick(); });
  defaults_timer_ = create_wall_timer(kDefaultsPeriod, [this]() { defaults_publisher_->publish(defaults_); });

  RCLCPP_INFO(get_logger(),
              "gait %s: L3 walks and turns, Square and Circle go sideways, L3 pressed in changes gait, "
              "R2 and L2 raise and lower the body, L1 and R1 twist it, R3 tilts it, the arrows push it, "
              "Select makes it follow the tilt of the joypad, Triangle comes to rest",
              name.c_str());
}

WalkSettings GaitNode::ReadWalkSettings() {
  WalkSettings settings{.step_length = declare_parameter<double>("step_length"),
                        .step_height = declare_parameter<double>("step_height"),
                        .limits = {.length = {.least = declare_parameter<double>("step_length_min"),
                                              .most = declare_parameter<double>("step_length_max")},
                                   .height = {.least = declare_parameter<double>("step_height_min"),
                                              .most = declare_parameter<double>("step_height_max")}},
                        .swing_time = declare_parameter<double>("swing_time")};
  const auto rest_x = declare_parameter<std::vector<double>>("rest_x");
  const auto rest_y = declare_parameter<std::vector<double>>("rest_y");
  if (rest_x.size() != kLegCount || rest_y.size() != kLegCount) {
    throw std::invalid_argument("rest_x and rest_y need one number for each of the six legs");
  }
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    settings.rests.at(leg) = {.x = rest_x.at(leg), .y = rest_y.at(leg)};
  }
  return settings;
}

BodyMoves GaitNode::ReadBodyMoves() {
  const auto radians = [this](const std::string& t_name) {
    return declare_parameter<double>(t_name) * kRadiansPerDegree;
  };
  const BodySettings settings{.shift_rate = declare_parameter<double>("body_shift_rate"),
                              .shift_most = declare_parameter<double>("body_shift_max"),
                              .up_rate = declare_parameter<double>("body_height_rate"),
                              .up = {.least = declare_parameter<double>("body_height_min"),
                                     .most = declare_parameter<double>("body_height_max")},
                              .yaw_rate = radians("body_yaw_rate_deg_s"),
                              .yaw_most = radians("body_yaw_max_deg"),
                              .tilt_rate = radians("body_tilt_rate_deg_s"),
                              .tilt_most = radians("body_tilt_max_deg")};

  const auto legs = model::ConfigurationPath(declare_parameter<std::string>("legs_script", "legs.lua"));
  // Which way a servo turns changes nothing here: its range is the same both ways from the rest.
  std::array<double, model::kJointCount> signs{};
  signs.fill(1.0);
  return BodyMoves{settings,
                   WalkReach{settings_.rests, settings_.limits.Largest(),
                             model::WalkPoseSolver{model::HexapodModel{model::LoadRobotConfiguration(legs)},
                                                   model::JointConvention{signs}, model::LoadBodyPivot(legs)}}};
}

hexapod_msgs::msg::GaitSettings GaitNode::SettingsInUse() const {
  const GaitEngine& engine = walk_.engine();
  hexapod_msgs::msg::GaitSettings settings;
  settings.gait = kGaits.at(engine.selected()).name;
  settings.speed = engine.pace();
  settings.step_length = engine.step_length();
  settings.step_height = engine.step_height();
  return settings;
}

void GaitNode::OnJoypad(const hexapod_msgs::msg::JoypadState& t_message) {
  const auto now = Clock::now();
  last_joypad_ = now;
  CheckTheBridge(now);
  wanted_ = joypad_.Read(
      {.left_x = t_message.left_x, .left_y = t_message.left_y, .square = t_message.square, .circle = t_message.circle});
  body_wanted_ = joypad_.ReadBody({.right_x = t_message.right_x,
                                   .right_y = t_message.right_y,
                                   .l2 = t_message.l2,
                                   .r2 = t_message.r2,
                                   .l1 = t_message.l1,
                                   .r1 = t_message.r1,
                                   .arrow_up = t_message.up,
                                   .arrow_down = t_message.down,
                                   .arrow_left = t_message.left,
                                   .arrow_right = t_message.right,
                                   .triangle = t_message.triangle});
  tilt_.Update({.select = t_message.select,
                .triangle = t_message.triangle,
                .playstation = t_message.playstation,
                .tilt = t_message.tilt_known
                            ? std::optional{Tilt{.roll = t_message.tilt_roll, .pitch = t_message.tilt_pitch}}
                            : std::nullopt});
  rest_.Update(t_message.triangle);
  if (next_gait_.Update(t_message.l3)) {
    Select(FollowingGait(walk_.engine().selected()));
  }
}

void GaitNode::OnSettings(const hexapod_msgs::msg::GaitSettings& t_message) {
  if (!t_message.gait.empty()) {
    if (const auto gait = FindGait(t_message.gait)) {
      Select(*gait);
    } else {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "refused the unknown gait '%s'",
                            t_message.gait.c_str());
    }
  }
  if (t_message.speed != 0.0) {
    try {
      walk_.SetPace(t_message.speed);
    } catch (const std::invalid_argument& error) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "refused the speed %f: %s", t_message.speed,
                            error.what());
    }
  }
  if (t_message.step_length != 0.0) {
    try {
      walk_.SetStepLength(t_message.step_length);
    } catch (const std::invalid_argument& error) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "refused the step length %f: %s",
                            t_message.step_length, error.what());
    }
  }
  if (t_message.step_height != 0.0) {
    try {
      walk_.SetStepHeight(t_message.step_height);
    } catch (const std::invalid_argument& error) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "refused the step height %f: %s",
                            t_message.step_height, error.what());
    }
  }
}

void GaitNode::Select(const std::size_t t_gait) {
  if (t_gait != walk_.engine().selected()) {
    walk_.Select(t_gait);
    RCLCPP_INFO(get_logger(), "gait %s", std::string{kGaits.at(t_gait).name}.c_str());
  }
}

void GaitNode::Tick() {
  const auto now = Clock::now();
  if (last_joypad_ && now - *last_joypad_ > joypad_timeout_) {
    last_joypad_.reset();
    wanted_ = {};
    body_wanted_ = {};
    next_gait_.Forget();
    rest_.Forget();
    tilt_.Forget();
    RCLCPP_WARN(get_logger(), "the joypad is silent, the feet go down");
  }
  CheckTheBridge(now);
  const Drive wanted = rest_.Apply(wanted_, last_joypad_.has_value(), walk_.engine().walking());
  TellTheTilt();
  body_wanted_.lean = tilt_.tilt();
  walk_.Advance(wanted, body_wanted_, std::chrono::duration<double>{now - last_tick_}.count());
  if (const auto leg = walk_.frozen_by()) {
    RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs,
                         "the walk is frozen: %s would not reach the next step. Move the body back, let go of L3, or "
                         "press Triangle to come to rest",
                         LegName(*leg).c_str());
  }
  if (const auto leg = walk_.body().held_by()) {
    RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "the body stops here: %s would not reach",
                         LegName(*leg).c_str());
  }
  last_tick_ = now;
  Publish();
}

BridgeSays GaitNode::HeardFromTheBridge(const Clock::time_point t_now) const {
  const auto is_old = [t_now](const std::optional<Said>& t_said) {
    return !t_said || t_now - t_said->at > kBridgeTimeout;
  };
  if (is_old(armed_) || is_old(follows_the_walk_)) {
    return BridgeSays::kSilent;
  }
  if (!armed_->is_so) {
    return BridgeSays::kStopped;
  }
  return follows_the_walk_->is_so ? BridgeSays::kFollowsTheWalk : BridgeSays::kFollowsAnother;
}

void GaitNode::CheckTheBridge(const Clock::time_point t_now) { tilt_.NoteBridge(HeardFromTheBridge(t_now)); }

void GaitNode::TellTheTilt() {
  if (const auto news = tilt_.TakeNews(); !news.empty()) {
    RCLCPP_INFO(get_logger(), "%s", std::string{news}.c_str());
  }
}

void GaitNode::Publish() {
  const GaitEngine& engine = walk_.engine();
  const BodyMove& body = walk_.body().move();
  hexapod_msgs::msg::GaitState message;
  message.gait = kGaits.at(engine.current()).name;
  message.selected = kGaits.at(engine.selected()).name;
  message.speed = engine.pace();
  message.walking = engine.walking();
  message.step_length = engine.step_length();
  message.step_height = engine.step_height();
  message.step_length_min = engine.limits().length.least;
  message.step_length_max = engine.limits().length.most;
  message.step_height_min = engine.limits().height.least;
  message.step_height_max = engine.limits().height.most;
  message.base_x = engine.base().x;
  message.base_y = engine.base().y;
  message.base_yaw = engine.base().yaw;
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    const FootOffset foot = engine.FootInBase(leg);
    message.foot_x.at(leg) = foot.x;
    message.foot_y.at(leg) = foot.y;
    message.foot_z.at(leg) = foot.z;
  }
  message.body_x = body.ahead;
  message.body_y = body.left;
  message.body_z = body.up;
  message.body_roll = body.roll;
  message.body_pitch = body.pitch;
  message.body_yaw = body.yaw;
  message.tilt_from_joypad = tilt_.on();
  if (const auto leg = walk_.frozen_by()) {
    message.frozen_by = LegName(*leg);
  }
  state_publisher_->publish(message);
}

}  // namespace hexapod::gait
