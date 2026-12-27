/**
 * @file preview_main.cc
 * @brief Entry point of the depth preview node.
 *
 * SPDX-License-Identifier: MIT
 */

#include <exception>
#include <memory>
#include <rclcpp/rclcpp.hpp>

#include "hexapod_perception/preview_node.h"

/** @return 0 when it was asked to stop, 1 when it could not start or broke */
int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  const auto logger = rclcpp::get_logger("depth_preview");
  int result = 0;
  try {
    rclcpp::spin(std::make_shared<hexapod::perception::PreviewNode>());
  } catch (const std::exception& error) {
    RCLCPP_FATAL(logger, "the preview stopped: %s", error.what());
    result = 1;
  } catch (...) {
    RCLCPP_FATAL(logger, "the preview stopped: unknown failure");
    result = 1;
  }
  rclcpp::shutdown();
  return result;
}
