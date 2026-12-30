/**
 * @file watchdog_node.h
 * @brief Listens to the streams of the camera and ends when one of them stops.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_WATCHDOG_NODE_H_
#define HEXAPOD_PERCEPTION_WATCHDOG_NODE_H_

#include <rclcpp/rclcpp.hpp>
#include <string>
#include <vector>

#include "hexapod_perception/camera_watchdog.h"
#include "sensor_msgs/msg/camera_info.hpp"

namespace hexapod::perception {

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
 *
 * A stall leaves the timer, and so the spinning, as a `std::runtime_error`
 * that names the topic.
 */
class WatchdogNode : public rclcpp::Node {
 public:
  /** @throws std::invalid_argument for a timeout that is none, no topic, or one without a name */
  explicit WatchdogNode(const rclcpp::NodeOptions& t_options = rclcpp::NodeOptions{});

 private:
  /** @brief One stream of the camera and whether it still arrives. */
  struct Stream {
    std::string topic;
    StallDetector detector;
    bool announced{false};
    rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr subscription;
  };

  void Check();

  StallDetector::Clock::duration patience_;
  std::vector<Stream> streams_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_WATCHDOG_NODE_H_
