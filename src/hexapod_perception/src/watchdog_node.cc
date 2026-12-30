/**
 * @file watchdog_node.cc
 * @brief Listens to the streams of the camera and ends when one of them stops.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/watchdog_node.h"

#include <chrono>
#include <cmath>
#include <stdexcept>

#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/imu.hpp"

namespace hexapod::perception {

namespace {

constexpr std::chrono::seconds kCheckPeriod{1};
constexpr double kDefaultTimeoutS{15.0};

StallDetector::Clock::duration Patience(const double t_seconds) {
  if (!std::isfinite(t_seconds) || t_seconds <= 0.0) {
    throw std::invalid_argument("timeout_s must be above zero");
  }
  return std::chrono::duration_cast<StallDetector::Clock::duration>(std::chrono::duration<double>{t_seconds});
}

}  // namespace

WatchdogNode::WatchdogNode(const rclcpp::NodeOptions& t_options)
    : rclcpp::Node{"camera_watchdog", t_options},
      patience_{Patience(declare_parameter<double>("timeout_s", kDefaultTimeoutS))} {
  const auto topics = declare_parameter<std::vector<std::string>>(
      "topics", std::vector<std::string>{"/d455/depth/camera_info", "/d455/color/camera_info"});
  if (topics.empty()) {
    throw std::invalid_argument("at least one topic to watch must be named");
  }
  const auto imu_topics = declare_parameter<std::vector<std::string>>("imu_topics", std::vector<std::string>{});
  // Reserved first: the callbacks keep the address of their stream.
  streams_.reserve(topics.size() + imu_topics.size());
  for (const std::string& topic : topics) {
    Watch<sensor_msgs::msg::CameraInfo>(topic, "no picture on " + topic + " any more: the camera has stalled");
  }
  for (const std::string& topic : imu_topics) {
    Watch<sensor_msgs::msg::Imu>(topic, "no sample on " + topic + " any more: the IMU has stalled");
  }
  timer_ = create_wall_timer(kCheckPeriod, [this]() { Check(); });
}

template <typename Message>
void WatchdogNode::Watch(const std::string& t_topic, const std::string& t_stalled) {
  if (t_topic.empty()) {
    throw std::invalid_argument("a topic to watch must have a name");
  }
  Stream& stream = streams_.emplace_back(Stream{.topic = t_topic,
                                                .stalled = t_stalled,
                                                .detector = StallDetector{patience_},
                                                .announced = false,
                                                .subscription = nullptr});
  stream.subscription = create_subscription<Message>(
      t_topic, rclcpp::SensorDataQoS{},
      [&stream](const Message& /*t_message*/) { stream.detector.Heard(StallDetector::Clock::now()); });
  RCLCPP_INFO(get_logger(), "watching %s", t_topic.c_str());
}

void WatchdogNode::Check() {
  const auto now = StallDetector::Clock::now();
  for (Stream& stream : streams_) {
    if (!stream.announced && stream.detector.armed()) {
      stream.announced = true;
      RCLCPP_INFO(get_logger(), "%s is delivering", stream.topic.c_str());
    }
    if (stream.detector.Stalled(now)) {
      throw std::runtime_error(stream.stalled);
    }
  }
}

}  // namespace hexapod::perception
