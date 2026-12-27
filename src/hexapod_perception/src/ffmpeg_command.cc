/**
 * @file ffmpeg_command.cc
 * @brief The ffmpeg that turns raw frames into an RTSP stream.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/ffmpeg_command.h"

#include <stdexcept>

namespace hexapod::perception {

std::vector<std::string> FfmpegCommand(const StreamOptions& t_options, const std::size_t t_width,
                                       const std::size_t t_height, const std::string_view t_pixel_format) {
  if (t_width == 0 || t_height == 0) {
    throw std::invalid_argument("ffmpeg cannot be started for a picture with no pixels");
  }
  const std::string rate = std::to_string(t_options.fps);
  std::vector<std::string> command{
      "ffmpeg",    "-hide_banner",
      "-loglevel", "warning",
      "-f",        "rawvideo",
      "-pix_fmt",  std::string{t_pixel_format},
      "-s",        std::to_string(t_width) + "x" + std::to_string(t_height),
      "-r",        rate,
      "-i",        "-",
      "-c:v",      t_options.encoder,
      "-b:v",      t_options.bitrate,
      "-g",        rate,
      "-pix_fmt",  "yuv420p",
  };
  if (t_options.encoder == "libx264") {
    command.insert(command.end(), {"-preset", "ultrafast", "-tune", "zerolatency"});
  }
  command.insert(command.end(), {"-f", "rtsp", "-rtsp_transport", "tcp", t_options.rtsp});
  return command;
}

}  // namespace hexapod::perception
