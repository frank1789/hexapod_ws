/**
 * @file calibration_reader.h
 * @brief The calibration of the camera, read from its topics into a DepthAlignment.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_CALIBRATION_READER_H_
#define HEXAPOD_PERCEPTION_CALIBRATION_READER_H_

#include <cstddef>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <string>

#include "hexapod_perception/depth_alignment.h"
#include "realsense2_camera_msgs/msg/extrinsics.hpp"
#include "sensor_msgs/msg/camera_info.hpp"

namespace hexapod::perception {

/** @brief The topics the calibration comes from. */
struct CalibrationTopics {
  std::string depth_info;
  std::string colour_info;
  /** @brief From the depth to the colour camera; the camera node sends it once and keeps it for whoever comes. */
  std::string depth_to_colour;
};

/**
 * @brief Follows the two lenses and the way between them, and has the alignment once all three are there.
 *
 * The messages about the lenses come with every picture, and a change in one,
 * as after a restart of the camera with another profile, makes another
 * alignment. A calibration that cannot be used is logged as an error and takes
 * the place of the one before: there is no alignment until a good one comes.
 */
class CalibrationReader {
 public:
  /** @param t_node outlives this object */
  CalibrationReader(rclcpp::Node& t_node, CalibrationTopics t_topics, std::size_t t_decimation);

  /** @brief Subscribe, or let go and forget what was read. Saying the same again changes nothing. */
  void Follow(bool t_wanted);

  /** @brief The alignment, or nullptr as long as Missing() has something to say. */
  [[nodiscard]] DepthAlignment* Alignment() { return alignment_ ? &*alignment_ : nullptr; }

  /** @brief The topics without a calibration that can be used, for a log line. */
  [[nodiscard]] std::string Missing() const;

  /** @brief The frame of the depth lens, in which a picture has to be. */
  [[nodiscard]] const std::string& DepthFrame() const { return depth_.frame; }
  /** @brief The frame of the colour lens, in which the result is. */
  [[nodiscard]] const std::string& ColourFrame() const { return colour_.frame; }

 private:
  struct Lens {
    std::string topic;
    std::string frame;
    std::optional<LensIntrinsics> intrinsics;
    rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr subscription;
  };

  void Subscribe(Lens& t_lens);
  void OnLens(Lens& t_lens, const sensor_msgs::msg::CameraInfo& t_info);
  void OnExtrinsics(const realsense2_camera_msgs::msg::Extrinsics& t_extrinsics);
  /** @brief Make the alignment out of what is there, or none. */
  void Rebuild();

  rclcpp::Node& node_;
  std::size_t decimation_;
  std::string extrinsics_topic_;
  Lens depth_;
  Lens colour_;
  std::optional<LensExtrinsics> extrinsics_;
  std::optional<DepthAlignment> alignment_;
  rclcpp::Subscription<realsense2_camera_msgs::msg::Extrinsics>::SharedPtr extrinsics_subscription_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_CALIBRATION_READER_H_
