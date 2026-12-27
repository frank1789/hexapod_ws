/**
 * @file preview_node.cc
 * @brief The depth picture, small and slow, for the dashboard.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/preview_node.h"

#include <chrono>
#include <stdexcept>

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

}  // namespace

PreviewNode::PreviewNode()
    : rclcpp::Node{"depth_preview"},
      input_topic_{declare_parameter<std::string>("input_topic", "/d455/depth/image_rect_raw")},
      decimation_{CheckedDecimation(declare_parameter<std::int64_t>("decimation", kDefaultDecimation))},
      gate_{declare_parameter<double>("rate_hz", kDefaultRateHz)} {
  const auto output_topic = declare_parameter<std::string>("output_topic", "dashboard/depth_preview");
  if (input_topic_.empty() || output_topic.empty()) {
    throw std::invalid_argument("input_topic and output_topic must be named");
  }
  // One picture kept: a viewer that falls behind gets the newest, not a queue.
  publisher_ = create_publisher<sensor_msgs::msg::Image>(output_topic, rclcpp::QoS{1});
  timer_ = create_wall_timer(kViewerPoll, [this]() { FollowViewers(); });
  RCLCPP_INFO(get_logger(), "%s, one pixel in %zu each way, to %s when somebody watches", input_topic_.c_str(),
              decimation_, publisher_->get_topic_name());
}

void PreviewNode::FollowViewers() {
  const bool watched = publisher_->get_subscription_count() > 0;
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
}

}  // namespace hexapod::perception
