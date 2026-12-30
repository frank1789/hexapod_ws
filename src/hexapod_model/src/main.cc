/**
 * @file main.cc
 * @brief Entry point of the node that turns the walk into joint angles.
 *
 * SPDX-License-Identifier: MIT
 */

#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <stdexcept>

#include "hexapod_model/walk_node.h"

/**
 * @brief Start the node that turns the walk into joint angles.
 *
 * Every failure is reported and returns non-zero, so a supervisor sees the node
 * fail rather than sit there having quietly given up.
 *
 * @return 0 on a clean shutdown, 1 if the node could not be brought up
 */
int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  const auto logger = rclcpp::get_logger("hexapod_model");

  try {
    rclcpp::spin(std::make_shared<hexapod::model::WalkNode>());
  } catch (const std::invalid_argument& error) {
    RCLCPP_FATAL(logger, "invalid configuration: %s", error.what());
    rclcpp::shutdown();
    return 1;
  } catch (const std::runtime_error& error) {
    RCLCPP_FATAL(logger, "runtime error: %s", error.what());
    rclcpp::shutdown();
    return 1;
  } catch (const std::exception& error) {
    RCLCPP_FATAL(logger, "error occurred: %s", error.what());
    rclcpp::shutdown();
    return 1;
  } catch (...) {
    RCLCPP_FATAL(logger, "unknown failure occurred");
    rclcpp::shutdown();
    return 1;
  }

  rclcpp::shutdown();
  return 0;
}
