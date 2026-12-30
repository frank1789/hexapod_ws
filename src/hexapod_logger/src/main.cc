/**
 * @file main.cc
 * @brief Entry point of the logger node.
 *
 * SPDX-License-Identifier: MIT
 */

#include <exception>
#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "hexapod_logger/logger_node.h"

/**
 * @brief Start the logger node.
 *
 * @return 0 on a clean shutdown, 1 if the node could not be brought up
 */
int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  const auto logger = rclcpp::get_logger("hexapod_logger");
  int result = 0;
  try {
    rclcpp::spin(std::make_shared<hexapod::logger::LoggerNode>());
  } catch (const std::exception& error) {
    RCLCPP_FATAL(logger, "the logger node stopped: %s", error.what());
    result = 1;
  } catch (...) {
    RCLCPP_FATAL(logger, "the logger node stopped: unknown failure");
    result = 1;
  }
  rclcpp::shutdown();
  return result;
}
