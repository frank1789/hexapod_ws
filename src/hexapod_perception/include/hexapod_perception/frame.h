/**
 * @file frame.h
 * @brief A picture from a topic, turned into the bytes ffmpeg reads.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_FRAME_H_
#define HEXAPOD_PERCEPTION_FRAME_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_perception/depth_heatmap.h"

namespace hexapod::perception {

/** @brief The fields of a `sensor_msgs/msg/Image` this node reads, and nothing of ROS. */
struct PictureView {
  std::size_t width{};
  std::size_t height{};
  /** @brief Bytes from the start of a row to the start of the next. */
  std::size_t step{};
  std::string_view encoding;
  bool big_endian{};
  std::span<const std::uint8_t> data;
};

/** @brief Bytes for ffmpeg, and the name ffmpeg has for their layout. */
struct Frame {
  std::span<const std::uint8_t> bytes;
  std::string_view pixel_format;
};

/**
 * @brief Turns the two pictures of the camera into raw video.
 *
 * - `rgb8`, the colour picture, goes through untouched: when its rows are not
 *   padded, the bytes returned are the ones that came in.
 * - `16UC1`, depth in millimetres, is drawn as a heatmap. That is done here
 *   and not with the `colorizer` filter of the camera node, which replaces
 *   the depth topic and takes the millimetres away from everybody else.
 */
class FrameConverter {
 public:
  /** @throws std::invalid_argument as DepthHeatmap does */
  FrameConverter(double t_depth_min_m, double t_depth_max_m);

  /**
   * @brief The frame for one picture.
   *
   * The bytes stay valid until the next call, and no longer than the picture
   * they were made from.
   *
   * @throws std::invalid_argument for a big-endian picture, an encoding other
   *         than `rgb8` and `16UC1`, an empty picture, or one shorter than its
   *         size says
   */
  [[nodiscard]] Frame Convert(const PictureView& t_picture);

 private:
  DepthHeatmap heatmap_;
  std::vector<std::uint8_t> buffer_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_FRAME_H_
