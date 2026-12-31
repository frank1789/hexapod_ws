/**
 * @file topic_rules.cc
 * @brief Which topics of the graph the logger must not listen to.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/topic_rules.h"

#include <algorithm>
#include <array>
#include <utility>

namespace hexapod::logger {

namespace {

using Reason = std::string_view;

constexpr Reason kPicture{"pictures are too heavy to read; camera_info tells how they come"};
constexpr Reason kPoints{"point clouds are too heavy to read"};

constexpr std::array<std::pair<std::string_view, Reason>, 11> kTypes{
    {{"sensor_msgs/msg/Image", kPicture},
     {"sensor_msgs/msg/CompressedImage", kPicture},
     {"stereo_msgs/msg/DisparityImage", kPicture},
     {"theora_image_transport/msg/Packet", kPicture},
     {"sensor_msgs/msg/PointCloud", kPoints},
     {"sensor_msgs/msg/PointCloud2", kPoints},
     {"realsense2_camera_msgs/msg/RGBD", kPicture},
     {"realsense2_camera_msgs/msg/Metadata", "the camera writes it only while it is read; camera_info says the same"},
     // Every message of these two is sent for its readers alone, see imu_callback() and publishFrame() of
     // realsense2_camera 4.59.2. What the configuration asks for is listened to before this is asked.
     {"sensor_msgs/msg/CameraInfo", "the camera sends it only while it is read; camera_info_topics has those that are"},
     {"sensor_msgs/msg/Imu", "the camera sends it only while it is read; imu_rate_hz above 0 reads it"},
     {"hexapod_msgs/msg/DashboardObstacles", "reading it makes the preview fetch the raw depth of the camera"}}};

/** @brief Whether it is that topic, in whatever namespace. */
constexpr bool IsNamed(const std::string_view t_topic, const std::string_view t_name) noexcept {
  return t_topic.ends_with(t_name) &&
         (t_topic.size() == t_name.size() || t_topic[t_topic.size() - t_name.size() - 1] == '/');
}

}  // namespace

std::optional<std::string_view> WhyNotCounted(const std::string_view t_topic, const std::string_view t_type) noexcept {
  if (IsNamed(t_topic, "write_interval")) {
    return "the bridge takes whoever reads it for a servo node";
  }
  if (IsNamed(t_topic, "gait/settings")) {
    return "the gateway takes whoever reads it for the gait node; gait/state says what became of it";
  }
  if (t_topic == kFeedTopic) {
    return "the logger writes it itself";
  }
  const auto* const heavy = std::ranges::find(kTypes, t_type, &std::pair<std::string_view, Reason>::first);
  return heavy == kTypes.end() ? std::nullopt : std::optional{heavy->second};
}

}  // namespace hexapod::logger
