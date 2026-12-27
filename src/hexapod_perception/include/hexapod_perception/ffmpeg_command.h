/**
 * @file ffmpeg_command.h
 * @brief The ffmpeg that turns raw frames into an RTSP stream.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_FFMPEG_COMMAND_H_
#define HEXAPOD_PERCEPTION_FFMPEG_COMMAND_H_

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_perception/stream_options.h"

namespace hexapod::perception {

/**
 * @brief The command line of ffmpeg, program name first.
 *
 * Raw video of the given size comes in on standard input and goes out as
 * H.264 over RTSP on TCP, with a keyframe every second: a viewer who joins
 * sees nothing until the next one. `-preset ultrafast -tune zerolatency` are
 * added for `libx264` only, because the hardware encoders reject a command
 * line that names options they do not have.
 *
 * @throws std::invalid_argument if the picture has no size
 */
[[nodiscard]] std::vector<std::string> FfmpegCommand(const StreamOptions& t_options, std::size_t t_width,
                                                     std::size_t t_height, std::string_view t_pixel_format);

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_FFMPEG_COMMAND_H_
