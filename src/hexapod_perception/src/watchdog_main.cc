/**
 * @file watchdog_main.cc
 * @brief Exits when the camera stops delivering, so that it gets restarted.
 *
 * SPDX-License-Identifier: MIT
 */

#include <exception>
#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "hexapod_perception/watchdog_node.h"

using hexapod::perception::WatchdogNode;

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
