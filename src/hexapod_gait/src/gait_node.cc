/**
 * @file gait_node.cc
 * @brief Walks with the joypad and publishes the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/gait_node.h"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace hexapod::gait {

namespace {

const std::string kTopicJoypad{"joypad/state"};
const std::string kTopicSettings{"gait/settings"};
const std::string kTopicState{"gait/state"};

/** @brief A press must not be dropped under load. */
constexpr int kInputDepth{10};

/** @brief Only the newest state matters. */
constexpr int kStateDepth{1};

/** @brief A sender repeats what it asks: the refusal is logged once in this many milliseconds. */
constexpr int kLogThrottleMs{5000};

constexpr std::int64_t kDefaultJoypadTimeoutMs{500};
constexpr double kDefaultRateHz{50.0};
constexpr double kFastestRateHz{1000.0};

}  // namespace

GaitNode::GaitNode(const rclcpp::NodeOptions& t_options)
    : rclcpp::Node("hexapod_gait", t_options),
      engine_{ReadWalkSettings()},
      joypad_{declare_parameter<double>("dead_zone"), declare_parameter<double>("stick_curve")} {
  const auto name = declare_parameter<std::string>("gait", std::string{kDefaultGait});
  const auto gait = FindGait(name);
  if (!gait) {
    throw std::invalid_argument("unknown gait: " + name);
  }
  engine_.Select(*gait);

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
  joypad_subscriber_ = create_subscription<hexapod_msgs::msg::JoypadState>(
      kTopicJoypad, rclcpp::QoS(kInputDepth),
      [this](const hexapod_msgs::msg::JoypadState& t_message) { OnJoypad(t_message); });
  settings_subscriber_ = create_subscription<hexapod_msgs::msg::GaitSettings>(
      kTopicSettings, rclcpp::QoS(kInputDepth),
      [this](const hexapod_msgs::msg::GaitSettings& t_message) { OnSettings(t_message); });
  timer_ = create_wall_timer(std::chrono::duration<double>{1.0 / rate_hz}, [this]() { Tick(); });

  RCLCPP_INFO(get_logger(),
              "gait %s: L3 walks and turns, Square and Circle go sideways, L3 pressed in changes gait, "
              "Triangle comes to rest",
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

void GaitNode::OnJoypad(const hexapod_msgs::msg::JoypadState& t_message) {
  last_joypad_ = Clock::now();
  wanted_ = joypad_.Read(
      {.left_x = t_message.left_x, .left_y = t_message.left_y, .square = t_message.square, .circle = t_message.circle});
  rest_.Update(t_message.triangle);
  if (next_gait_.Update(t_message.l3)) {
    Select(FollowingGait(engine_.selected()));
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
      engine_.SetPace(t_message.speed);
    } catch (const std::invalid_argument& error) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "refused the speed %f: %s", t_message.speed,
                            error.what());
    }
  }
  if (t_message.step_length != 0.0) {
    try {
      engine_.SetStepLength(t_message.step_length);
    } catch (const std::invalid_argument& error) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "refused the step length %f: %s",
                            t_message.step_length, error.what());
    }
  }
  if (t_message.step_height != 0.0) {
    try {
      engine_.SetStepHeight(t_message.step_height);
    } catch (const std::invalid_argument& error) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "refused the step height %f: %s",
                            t_message.step_height, error.what());
    }
  }
}

void GaitNode::Select(const std::size_t t_gait) {
  if (t_gait != engine_.selected()) {
    engine_.Select(t_gait);
    RCLCPP_INFO(get_logger(), "gait %s", std::string{kGaits.at(t_gait).name}.c_str());
  }
}

void GaitNode::Tick() {
  const auto now = Clock::now();
  if (last_joypad_ && now - *last_joypad_ > joypad_timeout_) {
    last_joypad_.reset();
    wanted_ = {};
    next_gait_.Forget();
    rest_.Forget();
    RCLCPP_WARN(get_logger(), "the joypad is silent, the feet go down");
  }
  const Drive wanted = rest_.Apply(wanted_, last_joypad_.has_value(), engine_.walking());
  engine_.Advance(wanted, std::chrono::duration<double>{now - last_tick_}.count());
  last_tick_ = now;
  Publish();
}

void GaitNode::Publish() {
  hexapod_msgs::msg::GaitState message;
  message.gait = kGaits.at(engine_.current()).name;
  message.selected = kGaits.at(engine_.selected()).name;
  message.speed = engine_.pace();
  message.walking = engine_.walking();
  message.step_length = engine_.step_length();
  message.step_height = engine_.step_height();
  message.step_length_min = engine_.limits().length.least;
  message.step_length_max = engine_.limits().length.most;
  message.step_height_min = engine_.limits().height.least;
  message.step_height_max = engine_.limits().height.most;
  message.base_x = engine_.base().x;
  message.base_y = engine_.base().y;
  message.base_yaw = engine_.base().yaw;
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    const FootOffset foot = engine_.FootInBase(leg);
    message.foot_x.at(leg) = foot.x;
    message.foot_y.at(leg) = foot.y;
    message.foot_z.at(leg) = foot.z;
  }
  state_publisher_->publish(message);
}

}  // namespace hexapod::gait
