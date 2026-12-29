/**
 * @file calibration_reader.cc
 * @brief The calibration of the camera, read from its topics into a DepthAlignment.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/calibration_reader.h"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace hexapod::perception {

namespace {

constexpr std::int64_t kComplainEveryMs{5000};

}  // namespace

CalibrationReader::CalibrationReader(rclcpp::Node& t_node, CalibrationTopics t_topics, const std::size_t t_decimation)
    : node_{t_node},
      decimation_{t_decimation},
      extrinsics_topic_{std::move(t_topics.depth_to_colour)},
      depth_{.topic = std::move(t_topics.depth_info), .frame = {}, .intrinsics = {}, .subscription = {}},
      colour_{.topic = std::move(t_topics.colour_info), .frame = {}, .intrinsics = {}, .subscription = {}} {}

void CalibrationReader::Follow(const bool t_wanted) {
  if (t_wanted == (extrinsics_subscription_ != nullptr)) {
    return;
  }
  if (!t_wanted) {
    // What was read may be of a camera that is started anew before the next viewer comes.
    extrinsics_subscription_.reset();
    extrinsics_.reset();
    for (Lens* lens : {&depth_, &colour_}) {
      lens->subscription.reset();
      lens->intrinsics.reset();
    }
    alignment_.reset();
    return;
  }
  Subscribe(depth_);
  Subscribe(colour_);
  // Sent once, when the camera starts: only a subscription as lasting as the publisher still gets it.
  extrinsics_subscription_ = node_.create_subscription<realsense2_camera_msgs::msg::Extrinsics>(
      extrinsics_topic_, rclcpp::QoS{1}.reliable().transient_local(),
      [this](const realsense2_camera_msgs::msg::Extrinsics& t_extrinsics) { OnExtrinsics(t_extrinsics); });
}

std::string CalibrationReader::Missing() const {
  std::string missing;
  const auto add = [&missing](const std::string& t_topic) { missing += (missing.empty() ? "" : ", ") + t_topic; };
  if (!depth_.intrinsics) {
    add(depth_.topic);
  }
  if (!colour_.intrinsics) {
    add(colour_.topic);
  }
  if (!extrinsics_) {
    add(extrinsics_topic_);
  }
  return missing;
}

void CalibrationReader::Subscribe(Lens& t_lens) {
  t_lens.subscription = node_.create_subscription<sensor_msgs::msg::CameraInfo>(
      t_lens.topic, rclcpp::QoS{1}.best_effort(),
      [this, &t_lens](const sensor_msgs::msg::CameraInfo& t_info) { OnLens(t_lens, t_info); });
}

void CalibrationReader::OnLens(Lens& t_lens, const sensor_msgs::msg::CameraInfo& t_info) {
  std::optional<LensIntrinsics> intrinsics;
  try {
    intrinsics = ReadIntrinsics(t_info.width, t_info.height, t_info.k, t_info.distortion_model, t_info.d);
    if (&t_lens == &depth_) {
      CheckRectified(*intrinsics);
    }
  } catch (const std::invalid_argument& error) {
    RCLCPP_ERROR_THROTTLE(node_.get_logger(), *node_.get_clock(), kComplainEveryMs, "%s cannot be used: %s",
                          t_lens.topic.c_str(), error.what());
    intrinsics.reset();
  }
  t_lens.frame = t_info.header.frame_id;
  if (intrinsics != t_lens.intrinsics) {
    t_lens.intrinsics = intrinsics;
    Rebuild();
  }
}

void CalibrationReader::OnExtrinsics(const realsense2_camera_msgs::msg::Extrinsics& t_extrinsics) {
  extrinsics_.reset();
  try {
    extrinsics_ = ReadExtrinsics(t_extrinsics.rotation, t_extrinsics.translation);
  } catch (const std::invalid_argument& error) {
    // Not throttled: it comes once.
    RCLCPP_ERROR(node_.get_logger(), "%s cannot be used: %s", extrinsics_topic_.c_str(), error.what());
  }
  Rebuild();
}

void CalibrationReader::Rebuild() {
  alignment_.reset();
  if (!depth_.intrinsics || !colour_.intrinsics || !extrinsics_) {
    return;
  }
  alignment_.emplace(*depth_.intrinsics, *colour_.intrinsics, *extrinsics_, decimation_);
  RCLCPP_INFO(node_.get_logger(), "the depth, %zux%zu, is laid over the colour picture, %zux%zu",
              depth_.intrinsics->width, depth_.intrinsics->height, colour_.intrinsics->width,
              colour_.intrinsics->height);
}

}  // namespace hexapod::perception
