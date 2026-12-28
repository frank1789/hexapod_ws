/**
 * @file main.cc
 * @brief Entry point of the gateway node.
 *
 * SPDX-License-Identifier: MIT
 */

#include <exception>
#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "hexapod_gateway/gateway_node.h"

/**
 * @brief Start the gateway node.
 *
 * @return 0 on a clean shutdown, 1 if the node could not be brought up
 */
int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  const auto logger = rclcpp::get_logger("hexapod_gateway");
  int result = 0;
  try {
    rclcpp::spin(std::make_shared<hexapod::gateway::GatewayNode>());
  } catch (const std::exception& error) {
    RCLCPP_FATAL(logger, "the gateway stopped: %s", error.what());
    result = 1;
  } catch (...) {
    RCLCPP_FATAL(logger, "the gateway stopped: unknown failure");
    result = 1;
  }
  rclcpp::shutdown();
  return result;
}
