/**
 * @file dashboard_node.cc
 * @brief Gives a viewer what the robot does not publish by itself.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_dashboard/dashboard_node.h"

#include <cstdint>
#include <stdexcept>
#include <vector>

#include "foxglove_msgs/msg/circle_annotation.hpp"
#include "foxglove_msgs/msg/color.hpp"
#include "foxglove_msgs/msg/point2.hpp"
#include "foxglove_msgs/msg/points_annotation.hpp"
#include "foxglove_msgs/msg/text_annotation.hpp"

namespace hexapod::dashboard {

namespace {

const std::string kTopicJointCommand{"joint_command"};
const std::string kTopicJointStates{"joint_states"};
const std::string kTopicMotionEnabled{"motion_enabled"};
const std::string kTopicServoReady{"servo_ready"};
const std::string kTopicGaitState{"gait/state"};
const std::string kTopicJoypadState{"joypad/state"};
const std::string kTopicHud{"dashboard/hud"};

/** @brief Only the newest of anything is drawn. */
constexpr int kDepth{1};

/** @brief A wrong pose is repeated by its sender: the refusal is logged once in this many milliseconds. */
constexpr int kLogThrottleMs{5000};

constexpr std::int64_t kDefaultSilenceMs{1000};
constexpr double kDefaultJointRateHz{20.0};
constexpr double kDefaultHudRateHz{10.0};
constexpr double kFastestRateHz{100.0};

foxglove_msgs::msg::Color ToMessage(const Colour& t_colour) {
  foxglove_msgs::msg::Color colour;
  colour.r = t_colour.r;
  colour.g = t_colour.g;
  colour.b = t_colour.b;
  colour.a = t_colour.a;
  return colour;
}

foxglove_msgs::msg::Point2 ToMessage(const Point& t_point) {
  foxglove_msgs::msg::Point2 point;
  point.x = t_point.x;
  point.y = t_point.y;
  return point;
}

foxglove_msgs::msg::ImageAnnotations ToMessage(const Hud& t_hud, const builtin_interfaces::msg::Time& t_stamp) {
  foxglove_msgs::msg::ImageAnnotations message;
  message.timestamp = t_stamp;
  for (const Line& line : t_hud.lines) {
    foxglove_msgs::msg::PointsAnnotation annotation;
    annotation.timestamp = t_stamp;
    annotation.type = foxglove_msgs::msg::PointsAnnotation::LINE_LIST;
    annotation.points = {ToMessage(line.from), ToMessage(line.to)};
    annotation.outline_color = ToMessage(line.colour);
    annotation.thickness = line.thickness;
    message.points.push_back(annotation);
  }
  for (const Circle& circle : t_hud.circles) {
    foxglove_msgs::msg::CircleAnnotation annotation;
    annotation.timestamp = t_stamp;
    annotation.position = ToMessage(circle.centre);
    annotation.diameter = circle.diameter;
    annotation.thickness = circle.thickness;
    annotation.outline_color = ToMessage(circle.outline);
    annotation.fill_color = ToMessage(circle.fill);
    message.circles.push_back(annotation);
  }
  for (const Text& text : t_hud.texts) {
    foxglove_msgs::msg::TextAnnotation annotation;
    annotation.timestamp = t_stamp;
    annotation.position = ToMessage(text.position);
    annotation.text = text.text;
    annotation.font_size = text.size;
    annotation.text_color = ToMessage(text.colour);
    message.texts.push_back(annotation);
  }
  return message;
}

double ReadRate(rclcpp::Node& t_node, const std::string& t_name, const double t_default) {
  const auto rate_hz = t_node.declare_parameter<double>(t_name, t_default);
  if (const bool usable = rate_hz > 0.0 && rate_hz <= kFastestRateHz; !usable) {
    throw std::invalid_argument(t_name + " must be above 0 and at most 100");
  }
  return rate_hz;
}

}  // namespace

DashboardNode::DashboardNode()
    : rclcpp::Node("hexapod_dashboard"), pose_{declare_parameter<std::vector<double>>("joint_signs")} {
  const auto silence_ms = declare_parameter<std::int64_t>("silence_ms", kDefaultSilenceMs);
  if (silence_ms <= 0) {
    throw std::invalid_argument("silence_ms must be above zero");
  }
  silence_ = std::chrono::milliseconds{silence_ms};
  const double joint_rate_hz = ReadRate(*this, "joint_rate_hz", kDefaultJointRateHz);
  const double hud_rate_hz = ReadRate(*this, "hud_rate_hz", kDefaultHudRateHz);
  const auto camera_info_topic = declare_parameter<std::string>("camera_info_topic");
  if (camera_info_topic.empty()) {
    throw std::invalid_argument("camera_info_topic must name the camera_info of the picture to draw over");
  }

  joint_publisher_ = create_publisher<sensor_msgs::msg::JointState>(kTopicJointStates, rclcpp::QoS(kDepth));
  hud_publisher_ = create_publisher<foxglove_msgs::msg::ImageAnnotations>(kTopicHud, rclcpp::QoS(kDepth));

  command_subscriber_ = create_subscription<sensor_msgs::msg::JointState>(
      kTopicJointCommand, rclcpp::QoS(kDepth),
      [this](const sensor_msgs::msg::JointState& t_message) { OnJointCommand(t_message); });
  armed_subscriber_ = create_subscription<std_msgs::msg::Bool>(
      kTopicMotionEnabled, rclcpp::QoS(kDepth),
      [this](const std_msgs::msg::Bool& t_message) { armed_ = {.value = t_message.data, .at = Clock::now()}; });
  ready_subscriber_ = create_subscription<std_msgs::msg::Bool>(
      kTopicServoReady, rclcpp::QoS(kDepth),
      [this](const std_msgs::msg::Bool& t_message) { servo_ready_ = {.value = t_message.data, .at = Clock::now()}; });
  gait_subscriber_ = create_subscription<hexapod_msgs::msg::GaitState>(
      kTopicGaitState, rclcpp::QoS(kDepth), [this](const hexapod_msgs::msg::GaitState& t_message) {
        walk_ = {.value = {.gait = t_message.gait,
                           .selected = t_message.selected,
                           .pace = t_message.speed,
                           .walking = t_message.walking,
                           .x = t_message.base_x,
                           .y = t_message.base_y,
                           .yaw = t_message.base_yaw},
                 .at = Clock::now()};
      });
  joypad_subscriber_ = create_subscription<hexapod_msgs::msg::JoypadState>(
      kTopicJoypadState, rclcpp::QoS(kDepth), [this](const hexapod_msgs::msg::JoypadState& t_message) {
        sticks_ = {.value = {.left_x = t_message.left_x,
                             .left_y = t_message.left_y,
                             .right_x = t_message.right_x,
                             .right_y = t_message.right_y},
                   .at = Clock::now()};
      });
  // Best effort hears a camera that publishes either way.
  camera_subscriber_ = create_subscription<sensor_msgs::msg::CameraInfo>(
      camera_info_topic, rclcpp::SensorDataQoS(), [this](const sensor_msgs::msg::CameraInfo& t_message) {
        picture_ = {
            .value = {.width = static_cast<double>(t_message.width), .height = static_cast<double>(t_message.height)},
            .at = Clock::now()};
      });

  joint_timer_ =
      create_wall_timer(std::chrono::duration<double>{1.0 / joint_rate_hz}, [this]() { PublishJointStates(); });
  hud_timer_ = create_wall_timer(std::chrono::duration<double>{1.0 / hud_rate_hz}, [this]() { PublishHud(); });

  RCLCPP_INFO(get_logger(), "joint_states shows the pose that was asked for; the overlay follows %s",
              camera_info_topic.c_str());
}

void DashboardNode::OnJointCommand(const sensor_msgs::msg::JointState& t_message) {
  try {
    pose_.Update(t_message.name, t_message.position);
  } catch (const std::invalid_argument& error) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "a pose was not shown: %s", error.what());
  }
}

void DashboardNode::PublishJointStates() {
  sensor_msgs::msg::JointState message;
  message.header.stamp = now();
  message.name.reserve(kJointCount);
  for (const ModelJoint& joint : kModelJoints) {
    message.name.emplace_back(joint.joint);
  }
  message.position.assign(pose_.angles().begin(), pose_.angles().end());
  joint_publisher_->publish(message);
}

void DashboardNode::PublishHud() {
  const auto picture = Fresh(picture_);
  if (!picture) {
    return;  // no picture to draw over
  }
  const Readings readings{
      .armed = Fresh(armed_), .servo_ready = Fresh(servo_ready_), .walk = Fresh(walk_), .sticks = Fresh(sticks_)};
  hud_publisher_->publish(ToMessage(ComposeHud(picture->width, picture->height, readings), now()));
}

}  // namespace hexapod::dashboard
