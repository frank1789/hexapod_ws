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

#include "hexapod_perception/camera_watchdog.h"
#include "sensor_msgs/msg/camera_info.hpp"

namespace {

using hexapod::perception::StallDetector;

constexpr std::chrono::seconds kCheckPeriod{1};
constexpr double kDefaultTimeoutS{15.0};

/**
 * @brief Listens to the calibration topic, which the camera node sends with
 *        every picture and which is a few hundred bytes.
 *
 * Listening to the pictures themselves would make the camera copy 24 MB/s to
 * this process for the sake of a timestamp.
 */
class WatchdogNode : public rclcpp::Node {
 public:
  WatchdogNode()
      : rclcpp::Node{"camera_watchdog"},
        topic_{declare_parameter<std::string>("topic", "/d455/depth/camera_info")},
        detector_{Patience(declare_parameter<double>("timeout_s", kDefaultTimeoutS))} {
    if (topic_.empty()) {
      throw std::invalid_argument("the topic to watch must be named");
    }
    subscription_ = create_subscription<sensor_msgs::msg::CameraInfo>(
        topic_, rclcpp::SensorDataQoS{},
        [this](const sensor_msgs::msg::CameraInfo& /*t_info*/) { detector_.Heard(StallDetector::Clock::now()); });
    timer_ = create_wall_timer(kCheckPeriod, [this]() { Check(); });
    RCLCPP_INFO(get_logger(), "watching %s", topic_.c_str());
  }

 private:
  static StallDetector::Clock::duration Patience(const double t_seconds) {
    if (!std::isfinite(t_seconds) || t_seconds <= 0.0) {
      throw std::invalid_argument("timeout_s must be above zero");
    }
    return std::chrono::duration_cast<StallDetector::Clock::duration>(std::chrono::duration<double>{t_seconds});
  }

  void Check() {
    if (!announced_ && detector_.armed()) {
      announced_ = true;
      RCLCPP_INFO(get_logger(), "the camera is delivering");
    }
    if (detector_.Stalled(StallDetector::Clock::now())) {
      throw std::runtime_error("no picture on " + topic_ + " any more: the camera has stalled");
    }
  }

  std::string topic_;
  StallDetector detector_;
  bool announced_{false};
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr subscription_;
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
