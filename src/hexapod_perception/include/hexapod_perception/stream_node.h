/**
 * @file stream_node.h
 * @brief One image topic, published to an RTSP server as H.264.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_STREAM_NODE_H_
#define HEXAPOD_PERCEPTION_STREAM_NODE_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <string>

#include "hexapod_perception/child_process.h"
#include "hexapod_perception/frame.h"
#include "hexapod_perception/rate_check.h"
#include "hexapod_perception/stream_options.h"
#include "sensor_msgs/msg/image.hpp"

namespace hexapod::perception {

/**
 * @brief Subscribes to one image topic and feeds an ffmpeg it owns.
 *
 * ```
 * <topic>, rgb8 or 16UC1  ->  raw frames on a pipe  ->  ffmpeg  ->  rtsp://...
 * ```
 *
 * MediaMTX starts this program when the first viewer asks for a path and
 * stops it when the last one leaves, so a stream nobody watches costs nothing.
 * ffmpeg is started on the first picture, which is what says the size.
 *
 * When ffmpeg cannot keep up, the write waits and the subscription drops the
 * pictures that arrive meanwhile: the stream falls behind in rate, never in
 * time.
 *
 * Pictures taken at another rate than the one ffmpeg was told are warned of
 * and streamed as they are: the video then runs at the wrong speed. Those
 * dropped for a slow ffmpeg are not counted, so that is a cause as well.
 *
 * Every failure is an exception out of the callback, which ends the spin: a
 * picture of the wrong kind, a size that changes, an ffmpeg that has gone.
 * MediaMTX then starts the program again.
 */
class StreamNode : public rclcpp::Node {
 public:
  /** @throws std::invalid_argument if the window of the heatmap is not one */
  explicit StreamNode(StreamOptions t_options);

  /** @brief Pictures handed to ffmpeg so far. */
  [[nodiscard]] std::uint64_t frames() const { return frames_; }

  /** @brief Let ffmpeg finish what it has, then stop it. */
  void StopEncoder();

 private:
  /** @brief What ffmpeg was started for; a picture that differs ends the stream. */
  struct Shape {
    std::size_t width{};
    std::size_t height{};
    std::string pixel_format;
    bool operator==(const Shape&) const = default;
  };

  void OnImage(const sensor_msgs::msg::Image& t_image);

  StreamOptions options_;
  FrameConverter converter_;
  RateCheck rate_check_;
  std::optional<Shape> shape_;
  std::unique_ptr<ChildProcess> encoder_;
  std::uint64_t frames_{0};
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr subscription_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_STREAM_NODE_H_
