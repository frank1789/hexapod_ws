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
  // Reserved first: the callbacks keep the address of their stream.
  streams_.reserve(topics.size());
  for (const std::string& topic : topics) {
    if (topic.empty()) {
      throw std::invalid_argument("a topic to watch must have a name");
    }
    Stream& stream = streams_.emplace_back(
        Stream{.topic = topic, .detector = StallDetector{patience_}, .announced = false, .subscription = nullptr});
    stream.subscription = create_subscription<sensor_msgs::msg::CameraInfo>(
        topic, rclcpp::SensorDataQoS{}, [&stream](const sensor_msgs::msg::CameraInfo& /*t_info*/) {
          stream.detector.Heard(StallDetector::Clock::now());
        });
    RCLCPP_INFO(get_logger(), "watching %s", topic.c_str());
  }
  timer_ = create_wall_timer(kCheckPeriod, [this]() { Check(); });
}

void WatchdogNode::Check() {
  const auto now = StallDetector::Clock::now();
  for (Stream& stream : streams_) {
    if (!stream.announced && stream.detector.armed()) {
      stream.announced = true;
      RCLCPP_INFO(get_logger(), "%s is delivering", stream.topic.c_str());
    }
    if (stream.detector.Stalled(now)) {
      throw std::runtime_error("no picture on " + stream.topic + " any more: the camera has stalled");
    }
  }
}

}  // namespace hexapod::perception
