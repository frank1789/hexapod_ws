/**
 * @file test_stream_options.cpp
 * @brief The command line of the streaming node, and the ffmpeg it leads to.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "hexapod_perception/ffmpeg_command.h"
#include "hexapod_perception/stream_options.h"

namespace {

using hexapod::perception::Environment;
using hexapod::perception::FfmpegCommand;
using hexapod::perception::ParseStreamOptions;
using hexapod::perception::StreamNodeName;
using hexapod::perception::StreamOptions;

Environment With(std::map<std::string, std::string> t_variables) {
  return [variables = std::move(t_variables)](const std::string& t_name) -> std::optional<std::string> {
    const auto found = variables.find(t_name);
    if (found == variables.end()) {
      return std::nullopt;
    }
    return found->second;
  };
}

const Environment kEmpty = With({});

StreamOptions Parse(const std::vector<std::string>& t_arguments, const Environment& t_environment = kEmpty) {
  return ParseStreamOptions(t_arguments, t_environment);
}

bool Follows(const std::vector<std::string>& t_command, const std::string& t_flag, const std::string& t_value) {
  const auto flag = std::ranges::find(t_command, t_flag);
  return flag != t_command.end() && std::next(flag) != t_command.end() && *std::next(flag) == t_value;
}

TEST(StreamOptions, TheTwoRequiredFlagsAreEnough) {
  const auto options = Parse({"--topic", "/d455/color/image_raw", "--rtsp", "rtsp://localhost:8554/color"});
  EXPECT_EQ(options.topic, "/d455/color/image_raw");
  EXPECT_EQ(options.rtsp, "rtsp://localhost:8554/color");
  EXPECT_EQ(options.fps, 30);
  EXPECT_EQ(options.encoder, "libx264");
  EXPECT_EQ(options.bitrate, "2M");
  EXPECT_DOUBLE_EQ(options.depth_min_m, 0.3);
  EXPECT_DOUBLE_EQ(options.depth_max_m, 4.0);
}

TEST(StreamOptions, AValueMayFollowAnEqualsSign) {
  const auto options = Parse({"--topic=/a", "--rtsp=rtsp://h/p?x=1", "--fps=15"});
  EXPECT_EQ(options.topic, "/a");
  EXPECT_EQ(options.rtsp, "rtsp://h/p?x=1");
  EXPECT_EQ(options.fps, 15);
}

TEST(StreamOptions, TheEnvironmentSetsTheDefaults) {
  const auto options = Parse({"--topic", "/a", "--rtsp", "rtsp://h/p"}, With({{"HEXAPOD_STREAM_FPS", "15"},
                                                                             {"HEXAPOD_STREAM_ENCODER", "h264_v4l2m2m"},
                                                                             {"HEXAPOD_STREAM_BITRATE", "800k"},
                                                                             {"HEXAPOD_STREAM_DEPTH_MIN_M", "0.5"},
                                                                             {"HEXAPOD_STREAM_DEPTH_MAX_M", "6"}}));
  EXPECT_EQ(options.fps, 15);
  EXPECT_EQ(options.encoder, "h264_v4l2m2m");
  EXPECT_EQ(options.bitrate, "800k");
  EXPECT_DOUBLE_EQ(options.depth_min_m, 0.5);
  EXPECT_DOUBLE_EQ(options.depth_max_m, 6.0);
}

TEST(StreamOptions, AFlagWinsOverTheEnvironment) {
  const auto options =
      Parse({"--topic", "/a", "--rtsp", "rtsp://h/p", "--bitrate", "4M"}, With({{"HEXAPOD_STREAM_BITRATE", "800k"}}));
  EXPECT_EQ(options.bitrate, "4M");
}

TEST(StreamOptions, AnEmptyVariableIsAsIfItWereNotSet) {
  const auto options = Parse({"--topic", "/a", "--rtsp", "rtsp://h/p"}, With({{"HEXAPOD_STREAM_ENCODER", ""}}));
  EXPECT_EQ(options.encoder, "libx264");
}

TEST(StreamOptions, WhatIsMissingOrWrongIsRefused) {
  EXPECT_THROW(Parse({"--rtsp", "rtsp://h/p"}), std::invalid_argument);
  EXPECT_THROW(Parse({"--topic", "/a"}), std::invalid_argument);
  EXPECT_THROW(Parse({"--topic", "/a", "--rtsp"}), std::invalid_argument);
  EXPECT_THROW(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p", "--colour", "red"}), std::invalid_argument);
  EXPECT_THROW(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p", "--fps", "fast"}), std::invalid_argument);
  EXPECT_THROW(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p", "--fps", "0"}), std::invalid_argument);
  EXPECT_THROW(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p", "--fps", "29.97"}), std::invalid_argument);
  EXPECT_THROW(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p", "--depth-min", "1m"}), std::invalid_argument);
  EXPECT_THROW(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p", "--depth-min", "4", "--depth-max", "4"}),
               std::invalid_argument);
  EXPECT_THROW(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p"}, With({{"HEXAPOD_STREAM_FPS", "many"}})),
               std::invalid_argument);
}

TEST(StreamNodeName, IsTakenFromThePathOfTheStream) {
  EXPECT_EQ(StreamNodeName("rtsp://localhost:8554/color"), "stream_color");
  EXPECT_EQ(StreamNodeName("rtsp://localhost:8554/depth"), "stream_depth");
  EXPECT_EQ(StreamNodeName("rtsp://h:8554/front-cam.2?user=a/b"), "stream_front_cam_2");
  EXPECT_EQ(StreamNodeName("rtsp://localhost:8554/"), "stream_topic");
  EXPECT_EQ(StreamNodeName(""), "stream_topic");
}

TEST(FfmpegCommand, DescribesThePictureItIsGiven) {
  const auto command = FfmpegCommand(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p"}), 848, 480, "bgr24");
  ASSERT_FALSE(command.empty());
  EXPECT_EQ(command.front(), "ffmpeg");
  EXPECT_EQ(command.back(), "rtsp://h/p");
  EXPECT_TRUE(Follows(command, "-s", "848x480"));
  EXPECT_TRUE(Follows(command, "-r", "30"));
  EXPECT_TRUE(Follows(command, "-g", "30"));
  EXPECT_TRUE(Follows(command, "-i", "-"));
  EXPECT_TRUE(Follows(command, "-c:v", "libx264"));
  EXPECT_TRUE(Follows(command, "-b:v", "2M"));
  EXPECT_TRUE(Follows(command, "-rtsp_transport", "tcp"));
  // The format of the input comes first, the format of the output after it.
  const auto input = std::ranges::find(command, "bgr24");
  const auto output = std::ranges::find(command, "yuv420p");
  ASSERT_NE(input, command.end());
  ASSERT_NE(output, command.end());
  EXPECT_LT(input, output);
  EXPECT_LT(input, std::ranges::find(command, "-i"));
}

TEST(FfmpegCommand, TunesOnlyTheSoftwareEncoder) {
  const auto software = FfmpegCommand(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p"}), 640, 480, "rgb24");
  EXPECT_TRUE(Follows(software, "-preset", "ultrafast"));
  EXPECT_TRUE(Follows(software, "-tune", "zerolatency"));

  const auto hardware =
      FfmpegCommand(Parse({"--topic", "/a", "--rtsp", "rtsp://h/p", "--encoder", "h264_v4l2m2m"}), 640, 480, "rgb24");
  EXPECT_EQ(std::ranges::count(hardware, "-preset"), 0);
  EXPECT_EQ(std::ranges::count(hardware, "-tune"), 0);
}

TEST(FfmpegCommand, RefusesAPictureWithNoSize) {
  const auto options = Parse({"--topic", "/a", "--rtsp", "rtsp://h/p"});
  EXPECT_THROW((void)FfmpegCommand(options, 0, 480, "rgb24"), std::invalid_argument);
  EXPECT_THROW((void)FfmpegCommand(options, 640, 0, "rgb24"), std::invalid_argument);
}

}  // namespace
