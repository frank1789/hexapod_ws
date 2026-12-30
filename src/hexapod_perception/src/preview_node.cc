/**
 * @file preview_node.cc
 * @brief The pictures of the depth sensor, small and slow, and what is near, for the dashboard.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/preview_node.h"

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace hexapod::perception {

namespace {

constexpr std::int64_t kMaxDecimation{16};
constexpr std::int64_t kDefaultDecimation{2};
constexpr double kDefaultRateHz{5.0};
constexpr double kDefaultInfraredRateHz{10.0};
constexpr double kDefaultNearM{0.3};
constexpr double kDefaultFarM{4.0};
constexpr const char* kColourEncoding{"bgr8"};
constexpr const char* kInfraredEncoding{"mono8"};
constexpr std::chrono::milliseconds kViewerPoll{500};
constexpr std::int64_t kWarnEveryMs{5000};
/** @brief Of 30 a second: a sixth of a second for the depth to follow. It has the same stamp and came just after. */
constexpr std::size_t kWaitingInfrared{5};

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

DepthHeatmap ReadHeatmap(rclcpp::Node& t_node) {
  const double near_m = t_node.declare_parameter<double>("near_m", kDefaultNearM);
  const double far_m = t_node.declare_parameter<double>("far_m", kDefaultFarM);
  return {near_m, far_m};
}

PictureView ToView(const sensor_msgs::msg::Image& t_image) {
  return {.width = t_image.width,
          .height = t_image.height,
          .step = t_image.step,
          .encoding = t_image.encoding,
          .big_endian = t_image.is_bigendian != 0,
          .data = t_image.data};
}

/** @brief A message of the same moment and size as the small picture, still without pixels. */
sensor_msgs::msg::Image EmptyLike(const sensor_msgs::msg::Image& t_image, const PreviewShape& t_shape) {
  sensor_msgs::msg::Image small;
  small.header = t_image.header;
  small.width = static_cast<std::uint32_t>(t_shape.width);
  small.height = static_cast<std::uint32_t>(t_shape.height);
  small.step = static_cast<std::uint32_t>(t_shape.step);
  small.encoding = t_image.encoding;
  small.is_bigendian = 0;
  return small;
}

/** @brief Give a picture the pixels, the size and the frame it has in the colour picture. */
void LayOver(sensor_msgs::msg::Image& t_image, const std::string& t_frame, const PreviewShape& t_shape,
             const std::vector<std::uint8_t>& t_pixels) {
  t_image.header.frame_id = t_frame;
  t_image.width = static_cast<std::uint32_t>(t_shape.width);
  t_image.height = static_cast<std::uint32_t>(t_shape.height);
  t_image.step = static_cast<std::uint32_t>(t_shape.step);
  t_image.data = t_pixels;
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
hexapod_msgs::msg::DashboardObstacles ToMessage(const std::vector<Obstacle>& t_obstacles,
                                                const sensor_msgs::msg::Image& t_preview) {
  ObstacleFields fields = ToFields(t_obstacles);
  hexapod_msgs::msg::DashboardObstacles message;
  message.stamp = t_preview.header.stamp;
  message.image_width = t_preview.width;
  message.image_height = t_preview.height;
  message.x = std::move(fields.x);
  message.y = std::move(fields.y);
  message.width = std::move(fields.width);
  message.height = std::move(fields.height);
  message.distance_m = std::move(fields.distance_m);
  return message;
}

}  // namespace

PreviewNode::PreviewNode(const rclcpp::NodeOptions& t_options)
    : rclcpp::Node{"depth_preview", t_options},
      input_topic_{declare_parameter<std::string>("input_topic", "/d455/depth/image_rect_raw")},
      infrared_input_topic_{declare_parameter<std::string>("infrared_input_topic", "/d455/infra1/image_rect_raw")},
      decimation_{CheckedDecimation(declare_parameter<std::int64_t>("decimation", kDefaultDecimation))},
      gate_{declare_parameter<double>("rate_hz", kDefaultRateHz)},
      infrared_gate_{declare_parameter<double>("infrared_rate_hz", kDefaultInfraredRateHz)},
      heatmap_{ReadHeatmap(*this)},
      obstacles_{ReadObstacleSettings(*this)} {
  const auto output_topic = declare_parameter<std::string>("output_topic", "dashboard/depth_preview");
  const auto colour_topic = declare_parameter<std::string>("colour_topic", "dashboard/depth");
  const auto infrared_topic = declare_parameter<std::string>("infrared_topic", "dashboard/infrared");
  const auto obstacle_topic = declare_parameter<std::string>("obstacle_topic", "dashboard/obstacles");
  if (input_topic_.empty() || infrared_input_topic_.empty() || output_topic.empty() || colour_topic.empty() ||
      infrared_topic.empty() || obstacle_topic.empty()) {
    throw std::invalid_argument("every topic must be named");
  }
  CalibrationTopics calibration{
      .depth_info = declare_parameter<std::string>("depth_info_topic", "/d455/depth/camera_info"),
      .colour_info = declare_parameter<std::string>("colour_info_topic", "/d455/color/camera_info"),
      .depth_to_colour = declare_parameter<std::string>("depth_to_colour_topic", "/d455/extrinsics/depth_to_color")};
  if (calibration.depth_info.empty() || calibration.colour_info.empty() || calibration.depth_to_colour.empty()) {
    throw std::invalid_argument("every topic must be named");
  }
  if (declare_parameter<bool>("depth_alignment", true)) {
    calibration_.emplace(*this, std::move(calibration), decimation_);
  }
  // One picture kept: a viewer that falls behind gets the newest, not a queue.
  publisher_ = create_publisher<sensor_msgs::msg::Image>(output_topic, rclcpp::QoS{1});
  colour_publisher_ = create_publisher<sensor_msgs::msg::Image>(colour_topic, rclcpp::QoS{1});
  infrared_publisher_ = create_publisher<sensor_msgs::msg::Image>(infrared_topic, rclcpp::QoS{1});
  obstacle_publisher_ = create_publisher<hexapod_msgs::msg::DashboardObstacles>(obstacle_topic, rclcpp::QoS{1});
  timer_ = create_wall_timer(kViewerPoll, [this]() { FollowViewers(); });
  RCLCPP_INFO(get_logger(),
              "one pixel in %zu each way, when somebody watches: %s, %s, to %s, in colour to %s, what is near in it "
              "to %s; %s to %s",
              decimation_, input_topic_.c_str(), calibration_ ? "laid over the colour picture" : "not aligned",
              publisher_->get_topic_name(), colour_publisher_->get_topic_name(), obstacle_publisher_->get_topic_name(),
              infrared_input_topic_.c_str(), infrared_publisher_->get_topic_name());
}

void PreviewNode::FollowViewers() {
  const auto follow = [this](const bool t_watched, const std::string& t_topic,
                             rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr& t_subscription,
                             void (PreviewNode::*t_on_image)(const sensor_msgs::msg::Image::ConstSharedPtr&)) {
    if (t_watched && !t_subscription) {
      t_subscription = create_subscription<sensor_msgs::msg::Image>(
          t_topic, rclcpp::SensorDataQoS{},
          [this, t_on_image](const sensor_msgs::msg::Image::ConstSharedPtr& t_image) { (this->*t_on_image)(t_image); });
      RCLCPP_INFO(get_logger(), "a viewer came: reading %s", t_topic.c_str());
    } else if (!t_watched && t_subscription) {
      t_subscription.reset();
      RCLCPP_INFO(get_logger(), "the last viewer left: no longer reading %s", t_topic.c_str());
    }
  };
  const bool is_infrared_watched = infrared_publisher_->get_subscription_count() > 0;
  // Any one is enough: the boxes and the colours are read from the small picture, watched or not. The infrared
  // picture is laid by the depth.
  const bool is_depth_wanted = (calibration_ && is_infrared_watched) || publisher_->get_subscription_count() > 0 ||
                               colour_publisher_->get_subscription_count() > 0 ||
                               obstacle_publisher_->get_subscription_count() > 0;
  if (calibration_) {
    calibration_->Follow(is_depth_wanted);
  }
  follow(is_depth_wanted, input_topic_, subscription_, &PreviewNode::OnDepth);
  follow(is_infrared_watched, infrared_input_topic_, infrared_subscription_, &PreviewNode::OnInfrared);
  if (!is_infrared_watched) {
    waiting_infrared_.clear();
    unpaired_depth_.reset();
  }
}

bool PreviewNode::Align(sensor_msgs::msg::Image& t_preview) {
  DepthAlignment* const alignment = calibration_->Alignment();
  if (alignment == nullptr) {
    RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kWarnEveryMs,
                         "no depth, no obstacles and no infrared picture: no calibration that can be used yet from %s",
                         calibration_->Missing().c_str());
    return false;
  }
  try {
    if (t_preview.header.frame_id != calibration_->DepthFrame()) {
      throw std::invalid_argument("it is in the frame '" + t_preview.header.frame_id + "' and the depth lens in '" +
                                  calibration_->DepthFrame() +
                                  "'. A picture the camera node aligned already needs depth_alignment off");
    }
    const PreviewShape shape = alignment->Align(ToView(t_preview), aligned_);
    LayOver(t_preview, calibration_->ColourFrame(), shape, aligned_);
  } catch (const std::invalid_argument& error) {
    RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kWarnEveryMs, "a depth picture was left out: %s", error.what());
    return false;
  }
  return true;
}

void PreviewNode::OnDepth(const sensor_msgs::msg::Image::ConstSharedPtr& t_image) {
  if (!gate_.Pass(RateGate::Clock::now())) {
    return;
  }
  auto preview = EmptyLike(*t_image, Decimate(ToView(*t_image), decimation_, pixels_));
  preview.data = pixels_;
  if (calibration_ && !Align(preview)) {
    return;
  }
  publisher_->publish(preview);

  if (colour_publisher_->get_subscription_count() > 0) {
    sensor_msgs::msg::Image coloured;
    coloured.header = preview.header;
    coloured.width = preview.width;
    coloured.height = preview.height;
    coloured.encoding = kColourEncoding;
    coloured.step = static_cast<std::uint32_t>(preview.width * std::tuple_size_v<Bgr>);
    heatmap_.Draw(preview.data, preview.width, preview.height, preview.step, coloured.data);
    colour_publisher_->publish(coloured);
  }

  // Read from the pixels that went out, so a box is where the viewer sees it,
  // and stamped as they are, so the viewer puts the two together.
  obstacle_publisher_->publish(ToMessage(obstacles_.Find(ToView(preview)), preview));

  if (calibration_ && infrared_subscription_) {
    if (unpaired_depth_) {
      RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kWarnEveryMs,
                           "no infrared picture: %s sent none of the moment of the last depth picture",
                           infrared_input_topic_.c_str());
    }
    unpaired_depth_ = t_image->header.stamp;
    PairInfrared();
  }
}

void PreviewNode::PairInfrared() {
  if (!unpaired_depth_) {
    return;
  }
  const auto pair = std::ranges::find(waiting_infrared_, *unpaired_depth_,
                                      [](const auto& t_waiting) { return t_waiting->header.stamp; });
  if (pair == waiting_infrared_.end()) {
    return;
  }
  const sensor_msgs::msg::Image::ConstSharedPtr infrared = *pair;
  unpaired_depth_.reset();
  waiting_infrared_.clear();
  if (infrared_gate_.Pass(RateGate::Clock::now())) {
    PublishInfrared(*infrared);
  }
}

void PreviewNode::OnInfrared(const sensor_msgs::msg::Image::ConstSharedPtr& t_image) {
  if (!calibration_) {
    if (infrared_gate_.Pass(RateGate::Clock::now())) {
      PublishInfrared(*t_image);
    }
    return;
  }
  // Held, not copied. Which one is wanted is known only when the depth of its moment has come.
  waiting_infrared_.push_back(t_image);
  if (waiting_infrared_.size() > kWaitingInfrared) {
    waiting_infrared_.pop_front();
  }
  PairInfrared();
}

void PreviewNode::PublishInfrared(const sensor_msgs::msg::Image& t_image) {
  std::vector<std::uint8_t> pixels;
  sensor_msgs::msg::Image preview;
  // Left out rather than thrown on: an exception ends the process, and that also makes the depth and the obstacles.
  try {
    if (t_image.encoding != kInfraredEncoding) {
      throw std::invalid_argument("the picture is " + t_image.encoding + ", expected " + kInfraredEncoding);
    }
    preview = EmptyLike(t_image, Decimate(ToView(t_image), decimation_, pixels));
    preview.data = pixels;
    if (calibration_) {
      // It may have gone since the depth came: then there is no place for this picture either.
      const DepthAlignment* const alignment = calibration_->Alignment();
      if (alignment == nullptr) {
        throw std::invalid_argument("there is no calibration any more");
      }
      const PreviewShape shape = alignment->AlignInfrared(ToView(preview), pixels);
      LayOver(preview, calibration_->ColourFrame(), shape, pixels);
      preview.encoding = kColourEncoding;
    }
  } catch (const std::invalid_argument& error) {
    RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kWarnEveryMs, "an infrared picture was left out: %s",
                         error.what());
    return;
  }
  infrared_publisher_->publish(preview);
}

}  // namespace hexapod::perception
