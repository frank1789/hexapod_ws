/**
 * @file main.cc
 * @brief Entry point of the gait node.
 *
 * SPDX-License-Identifier: MIT
 */

#include <exception>
#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "hexapod_gait/gait_node.h"

/**
 * @brief Start the gait node.
 *
 * @return 0 on a clean shutdown, 1 if the node could not be brought up
 */
int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  const auto logger = rclcpp::get_logger("hexapod_gait");
  int result = 0;
  try {
    rclcpp::spin(std::make_shared<hexapod::gait::GaitNode>());
  } catch (const std::exception& error) {
    RCLCPP_FATAL(logger, "the gait node stopped: %s", error.what());
    result = 1;
  } catch (...) {
    RCLCPP_FATAL(logger, "the gait node stopped: unknown failure");
    result = 1;
  }
  rclcpp::shutdown();
  return result;
}
