/**
 * @file stream_options.h
 * @brief What the streaming node was asked to do, from its command line.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_STREAM_OPTIONS_H_
#define HEXAPOD_PERCEPTION_STREAM_OPTIONS_H_

#include <functional>
#include <optional>
#include <span>
#include <string>

namespace hexapod::perception {

/** @brief One topic, one RTSP path, and how the picture is encoded. */
struct StreamOptions {
  /** @brief The image topic to read. */
  std::string topic;
  /** @brief Where ffmpeg publishes, for example `rtsp://localhost:8554/color`. */
  std::string rtsp;
  /** @brief Frames a second declared to ffmpeg. */
  int fps{30};
  /** @brief The ffmpeg video encoder; `h264_v4l2m2m` is the one in the Pi 4. */
  std::string encoder{"libx264"};
  /** @brief Target bitrate, as ffmpeg writes it: `2M`, `800k`. */
  std::string bitrate{"2M"};
  /** @brief Distance in metres drawn at the near end of the heatmap. */
  double depth_min_m{0.3};
  /** @brief Distance in metres drawn at the far end of the heatmap. */
  double depth_max_m{4.0};
};

/** @brief Looks a variable of the environment up; empty when it is not set. */
using Environment = std::function<std::optional<std::string>(const std::string&)>;

/**
 * @brief Read the options from the arguments that follow the program name.
 *
 * `--topic` and `--rtsp` are required. The others fall back on
 * `HEXAPOD_STREAM_FPS`, `_ENCODER`, `_BITRATE`, `_DEPTH_MIN_M` and
 * `_DEPTH_MAX_M`, then on the defaults of StreamOptions. A flag takes its
 * value as the next argument or after an equals sign.
 *
 * @throws std::invalid_argument for an unknown flag, a missing value, a number
 *         that is not one, a rate below 1, or a far distance not beyond the
 *         near one
 */
[[nodiscard]] StreamOptions ParseStreamOptions(std::span<const std::string> t_arguments,
                                               const Environment& t_environment);

/** @brief The text printed when the command line is wrong. */
[[nodiscard]] std::string StreamUsage();

/**
 * @brief The name of the node that streams to this address.
 *
 * MediaMTX runs one node for each path somebody watches, and two nodes of one
 * name on one graph cannot be told apart. The name is `stream_` and the last
 * part of the path, `stream_color` for `rtsp://localhost:8554/color`, with
 * every character a node name cannot hold replaced by `_`.
 */
[[nodiscard]] std::string StreamNodeName(const std::string& t_rtsp);

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_STREAM_OPTIONS_H_
