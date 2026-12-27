/**
 * @file stream_main.cc
 * @brief Entry point of the streaming node.
 *
 * SPDX-License-Identifier: MIT
 */

#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "hexapod_perception/stream_node.h"
#include "hexapod_perception/stream_options.h"

namespace {

/** @brief What the command line asked for was not understood. */
constexpr int kBadUsage{2};

std::optional<std::string> FromEnvironment(const std::string& t_name) {
  // NOLINTNEXTLINE(concurrency-mt-unsafe): read once, before any thread is started
  const char* value = std::getenv(t_name.c_str());
  if (value == nullptr) {
    return std::nullopt;
  }
  return std::string{value};
}

}  // namespace

/**
 * @brief Stream one image topic to an RTSP server.
 *
 * @return 0 when it was asked to stop, 1 when the stream broke, 2 when the
 *         command line was wrong
 */
int main(int argc, char** argv) {
  // rclcpp takes the arguments meant for ROS and leaves the others, the
  // program name first. It also installs the handler that ends the spin on
  // SIGINT and on the SIGTERM MediaMTX sends when the last viewer leaves.
  const std::vector<std::string> arguments = rclcpp::init_and_remove_ros_arguments(argc, argv);

  // A write into an ffmpeg that has gone must fail, not end this process.
  std::signal(SIGPIPE, SIG_IGN);  // NOLINT(cppcoreguidelines-pro-type-cstyle-cast): SIG_IGN is a macro of the C library

  const auto logger = rclcpp::get_logger("stream_topic");
  int result = 0;
  std::shared_ptr<hexapod::perception::StreamNode> node;
  try {
    const auto options = hexapod::perception::ParseStreamOptions(
        std::span{arguments}.subspan(arguments.empty() ? 0 : 1), FromEnvironment);
    node = std::make_shared<hexapod::perception::StreamNode>(options);
    rclcpp::spin(node);
  } catch (const std::invalid_argument& error) {
    if (node) {
      RCLCPP_FATAL(logger, "the stream stopped: %s", error.what());
      result = 1;
    } else {
      std::cerr << "hexapod_stream_node: " << error.what() << '\n' << hexapod::perception::StreamUsage();
      result = kBadUsage;
    }
  } catch (const std::runtime_error& error) {
    RCLCPP_FATAL(logger, "the stream stopped: %s", error.what());
    result = 1;
  } catch (const std::exception& error) {
    RCLCPP_FATAL(logger, "the stream stopped: %s", error.what());
    result = 1;
  } catch (...) {
    RCLCPP_FATAL(logger, "the stream stopped: unknown failure");
    result = 1;
  }

  if (node) {
    try {
      node->StopEncoder();
    } catch (const std::exception& error) {
      RCLCPP_ERROR(logger, "ffmpeg did not stop cleanly: %s", error.what());
    }
    RCLCPP_INFO(logger, "stopped after %llu frames", static_cast<unsigned long long>(node->frames()));
  }
  rclcpp::shutdown();
  return result;
}
