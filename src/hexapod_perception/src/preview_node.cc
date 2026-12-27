/**
 * @file preview_node.cc
 * @brief The depth picture, small and slow, and what is near in it, for the dashboard.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/preview_node.h"

#include <chrono>
#include <stdexcept>
#include <utility>

namespace hexapod::perception {

namespace {

constexpr std::int64_t kMaxDecimation{16};
constexpr std::int64_t kDefaultDecimation{2};
constexpr double kDefaultRateHz{5.0};
constexpr std::chrono::milliseconds kViewerPoll{500};

std::size_t CheckedDecimation(const std::int64_t t_value) {
  if (t_value < 1 || t_value > kMaxDecimation) {
    throw std::invalid_argument("decimation must be between 1 and 16");
  }
  return static_cast<std::size_t>(t_value);
}

/** @brief A side of the grid as a parameter gives it; ObstacleGrid checks it against the picture. */
std::size_t CheckedCells(const std::string& t_name, const std::int64_t t_value) {
  if (t_value < 1) {
    throw std::invalid_argument(t_name + " must be at least 1");
  }
  return static_cast<std::size_t>(t_value);
}

/** @brief Reads the four parameters of the obstacles, in the order they are documented. */
ObstacleSettings ReadObstacleSettings(rclcpp::Node& t_node) {
  ObstacleSettings settings;
  settings.distance_m = t_node.declare_parameter<double>("obstacle_distance_m", kDefaultObstacleDistanceM);
  settings.fraction = t_node.declare_parameter<double>("obstacle_fraction", kDefaultObstacleFraction);
  settings.columns = CheckedCells(
      "obstacle_columns",
      t_node.declare_parameter<std::int64_t>("obstacle_columns", static_cast<std::int64_t>(kDefaultObstacleFields)));
  settings.rows = CheckedCells("obstacle_rows", t_node.declare_parameter<std::int64_t>(
                                                    "obstacle_rows", static_cast<std::int64_t>(kDefaultObstacleRows)));
  return settings;
}

/** @brief The obstacles of one preview. None is empty arrays, and that is what clears a viewer. */
hexapod_msgs::msg::DashboardObstacles ToMessage(const std::vector<Obstacle>& t_obstacles, const PreviewShape& t_shape,
                                                const builtin_interfaces::msg::Time& t_stamp) {
  ObstacleFields fields = ToFields(t_obstacles);
  hexapod_msgs::msg::DashboardObstacles message;
  message.stamp = t_stamp;
  message.image_width = static_cast<std::uint32_t>(t_shape.width);
  message.image_height = static_cast<std::uint32_t>(t_shape.height);
  message.x = std::move(fields.x);
  message.y = std::move(fields.y);
  message.width = std::move(fields.width);
  message.height = std::move(fields.height);
  message.distance_m = std::move(fields.distance_m);
  return message;
}

}  // namespace

PreviewNode::PreviewNode()
    : rclcpp::Node{"depth_preview"},
      input_topic_{declare_parameter<std::string>("input_topic", "/d455/depth/image_rect_raw")},
      decimation_{CheckedDecimation(declare_parameter<std::int64_t>("decimation", kDefaultDecimation))},
      gate_{declare_parameter<double>("rate_hz", kDefaultRateHz)},
      obstacles_{ReadObstacleSettings(*this)} {
  const auto output_topic = declare_parameter<std::string>("output_topic", "dashboard/depth_preview");
  const auto obstacle_topic = declare_parameter<std::string>("obstacle_topic", "dashboard/obstacles");
  if (input_topic_.empty() || output_topic.empty() || obstacle_topic.empty()) {
    throw std::invalid_argument("input_topic, output_topic and obstacle_topic must be named");
  }
  // One picture kept: a viewer that falls behind gets the newest, not a queue.
  publisher_ = create_publisher<sensor_msgs::msg::Image>(output_topic, rclcpp::QoS{1});
  obstacle_publisher_ = create_publisher<hexapod_msgs::msg::DashboardObstacles>(obstacle_topic, rclcpp::QoS{1});
  timer_ = create_wall_timer(kViewerPoll, [this]() { FollowViewers(); });
  RCLCPP_INFO(get_logger(), "%s, one pixel in %zu each way, to %s and what is near in it to %s, when somebody watches",
              input_topic_.c_str(), decimation_, publisher_->get_topic_name(), obstacle_publisher_->get_topic_name());
}

void PreviewNode::FollowViewers() {
  // Either is enough: the boxes are read from the picture, watched or not.
  const bool watched = publisher_->get_subscription_count() > 0 || obstacle_publisher_->get_subscription_count() > 0;
  if (watched && !subscription_) {
    subscription_ = create_subscription<sensor_msgs::msg::Image>(
        input_topic_, rclcpp::SensorDataQoS{}, [this](const sensor_msgs::msg::Image& t_image) { OnImage(t_image); });
    RCLCPP_INFO(get_logger(), "a viewer came: reading %s", input_topic_.c_str());
  } else if (!watched && subscription_) {
    subscription_.reset();
    RCLCPP_INFO(get_logger(), "the last viewer left: no longer reading %s", input_topic_.c_str());
  }
}

void PreviewNode::OnImage(const sensor_msgs::msg::Image& t_image) {
  if (!gate_.Pass(RateGate::Clock::now())) {
    return;
  }
  const PreviewShape shape = Decimate({.width = t_image.width,
                                       .height = t_image.height,
                                       .step = t_image.step,
                                       .encoding = t_image.encoding,
                                       .big_endian = t_image.is_bigendian != 0,
                                       .data = t_image.data},
                                      decimation_, pixels_);
  sensor_msgs::msg::Image preview;
  preview.header = t_image.header;
  preview.width = static_cast<std::uint32_t>(shape.width);
  preview.height = static_cast<std::uint32_t>(shape.height);
  preview.step = static_cast<std::uint32_t>(shape.step);
  preview.encoding = t_image.encoding;
  preview.is_bigendian = 0;
  preview.data = pixels_;
  publisher_->publish(preview);

  // Read from the pixels that went out, so a box is where the viewer sees it,
  // and stamped as they are, so the viewer puts the two together.
  const auto obstacles = obstacles_.Find({.width = shape.width,
                                          .height = shape.height,
                                          .step = shape.step,
                                          .encoding = preview.encoding,
                                          .big_endian = false,
                                          .data = pixels_});
  obstacle_publisher_->publish(ToMessage(obstacles, shape, preview.header.stamp));
}

}  // namespace hexapod::perception
