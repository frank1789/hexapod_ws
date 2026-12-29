/**
 * @file stream_node.cc
 * @brief One image topic, published to an RTSP server as H.264.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/stream_node.h"

#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "hexapod_perception/ffmpeg_command.h"

namespace hexapod::perception {

namespace {

/** @brief How long ffmpeg has to send what it holds before it is killed. */
constexpr std::chrono::milliseconds kEncoderPatience{5000};
/** @brief How long until the wrong rate is said again. */
constexpr std::int64_t kWarnEveryMs{60000};

}  // namespace

StreamNode::StreamNode(StreamOptions t_options)
    : rclcpp::Node{StreamNodeName(t_options.rtsp)},
      options_{std::move(t_options)},
      converter_{options_.depth_min_m, options_.depth_max_m},
      rate_check_{static_cast<double>(options_.fps)} {
  subscription_ = create_subscription<sensor_msgs::msg::Image>(
      options_.topic, rclcpp::SensorDataQoS{}, [this](const sensor_msgs::msg::Image& t_image) { OnImage(t_image); });
  RCLCPP_INFO(get_logger(), "streaming %s to %s via %s", options_.topic.c_str(), options_.rtsp.c_str(),
              options_.encoder.c_str());
}

void StreamNode::OnImage(const sensor_msgs::msg::Image& t_image) {
  if (const auto measured_hz = rate_check_.Heard(RateCheck::Clock::now())) {
    RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), kWarnEveryMs,
        "%s: took %.1f pictures a second and ffmpeg was told %d, so the video runs at the wrong speed. "
        "Either HEXAPOD_DEPTH_PROFILE or HEXAPOD_COLOR_PROFILE differs between here and the camera, "
        "or pictures are lost, as when the encoder cannot keep up",
        options_.topic.c_str(), *measured_hz, options_.fps);
  }
  const Frame frame = converter_.Convert({.width = t_image.width,
                                          .height = t_image.height,
                                          .step = t_image.step,
                                          .encoding = t_image.encoding,
                                          .big_endian = t_image.is_bigendian != 0,
                                          .data = t_image.data});
  Shape shape{.width = t_image.width, .height = t_image.height, .pixel_format = std::string{frame.pixel_format}};

  if (!shape_) {
    RCLCPP_INFO(get_logger(), "%zux%zu %s, starting ffmpeg", shape.width, shape.height, shape.pixel_format.c_str());
    encoder_ = std::make_unique<ChildProcess>(FfmpegCommand(options_, shape.width, shape.height, shape.pixel_format));
    shape_ = std::move(shape);
  } else if (shape != *shape_) {
    throw std::runtime_error(options_.topic + " changed its size or its encoding while it was streamed");
  }

  encoder_->Write(frame.bytes);
  ++frames_;
}

void StreamNode::StopEncoder() {
  if (encoder_) {
    encoder_->Close(kEncoderPatience);
    encoder_.reset();
  }
}

}  // namespace hexapod::perception
