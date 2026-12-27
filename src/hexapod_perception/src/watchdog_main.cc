/**
 * @file watchdog_main.cc
 * @brief Exits when the camera stops delivering, so that it gets restarted.
 *
 * SPDX-License-Identifier: MIT
 */

#include <chrono>
#include <cmath>
#include <exception>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#include "hexapod_perception/camera_watchdog.h"
#include "sensor_msgs/msg/camera_info.hpp"

namespace {

using hexapod::perception::StallDetector;

constexpr std::chrono::seconds kCheckPeriod{1};
constexpr double kDefaultTimeoutS{15.0};

/**
 * @brief Listens to the calibration topics, which the camera node sends with
 *        every picture and which are a few hundred bytes each.
 *
 * Listening to the pictures themselves would make the camera copy 24 MB/s to
 * this process for the sake of a timestamp.
 *
 * Every stream is watched by itself, and one that stalls is enough. On
 * 27 December 2026 the colour stopped while the depth went on for a quarter
 * of an hour: a watchdog on the depth alone said nothing all that time. A
 * stream that never delivered is not watched, so one that is switched off
 * costs nothing.
 */
class WatchdogNode : public rclcpp::Node {
 public:
  WatchdogNode()
      : rclcpp::Node{"camera_watchdog"}, patience_{Patience(declare_parameter<double>("timeout_s", kDefaultTimeoutS))} {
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

 private:
  static StallDetector::Clock::duration Patience(const double t_seconds) {
    if (!std::isfinite(t_seconds) || t_seconds <= 0.0) {
      throw std::invalid_argument("timeout_s must be above zero");
    }
    return std::chrono::duration_cast<StallDetector::Clock::duration>(std::chrono::duration<double>{t_seconds});
  }

  /** @brief One stream of the camera and whether it still arrives. */
  struct Stream {
    std::string topic;
    StallDetector detector;
    bool announced{false};
    rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr subscription;
  };

  void Check() {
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

  StallDetector::Clock::duration patience_;
  std::vector<Stream> streams_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace

/** @return 0 when it was asked to stop, 1 when the camera stalled or it could not start */
int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  const auto logger = rclcpp::get_logger("camera_watchdog");
  int result = 0;
  try {
    rclcpp::spin(std::make_shared<WatchdogNode>());
  } catch (const std::exception& error) {
    RCLCPP_FATAL(logger, "%s", error.what());
    result = 1;
  } catch (...) {
    RCLCPP_FATAL(logger, "unknown failure");
    result = 1;
  }
  rclcpp::shutdown();
  return result;
}
