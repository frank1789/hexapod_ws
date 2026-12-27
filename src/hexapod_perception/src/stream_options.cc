/**
 * @file stream_options.cc
 * @brief What the streaming node was asked to do, from its command line.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/stream_options.h"

#include <cstddef>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace hexapod::perception {

namespace {

/** @brief The whole of a text as a number, or an error that names the flag. */
double ToNumber(const std::string& t_text, const std::string_view t_name) {
  std::size_t used{0};
  double value{};
  try {
    value = std::stod(t_text, &used);
  } catch (const std::exception&) {
    used = 0;
  }
  if (used == 0 || used != t_text.size()) {
    throw std::invalid_argument(std::string{t_name} + " needs a number, not '" + t_text + "'");
  }
  return value;
}

int ToRate(const std::string& t_text, const std::string_view t_name) {
  constexpr double kHighest{1000.0};
  const double value = ToNumber(t_text, t_name);
  if (value < 1.0 || value > kHighest || value != static_cast<double>(static_cast<int>(value))) {
    throw std::invalid_argument(std::string{t_name} + " needs a whole number from 1 to 1000, not '" + t_text + "'");
  }
  return static_cast<int>(value);
}

/** @brief The variable, when it is set to something. */
std::optional<std::string> Override(const Environment& t_environment, const std::string& t_name) {
  auto value = t_environment(t_name);
  if (value && value->empty()) {
    return std::nullopt;
  }
  return value;
}

}  // namespace

StreamOptions ParseStreamOptions(const std::span<const std::string> t_arguments, const Environment& t_environment) {
  StreamOptions options;
  if (const auto fps = Override(t_environment, "HEXAPOD_STREAM_FPS")) {
    options.fps = ToRate(*fps, "HEXAPOD_STREAM_FPS");
  }
  if (auto encoder = Override(t_environment, "HEXAPOD_STREAM_ENCODER")) {
    options.encoder = std::move(*encoder);
  }
  if (auto bitrate = Override(t_environment, "HEXAPOD_STREAM_BITRATE")) {
    options.bitrate = std::move(*bitrate);
  }
  if (const auto near = Override(t_environment, "HEXAPOD_STREAM_DEPTH_MIN_M")) {
    options.depth_min_m = ToNumber(*near, "HEXAPOD_STREAM_DEPTH_MIN_M");
  }
  if (const auto far = Override(t_environment, "HEXAPOD_STREAM_DEPTH_MAX_M")) {
    options.depth_max_m = ToNumber(*far, "HEXAPOD_STREAM_DEPTH_MAX_M");
  }

  for (std::size_t index = 0; index < t_arguments.size(); ++index) {
    std::string flag = t_arguments[index];
    std::string value;
    if (const auto equals = flag.find('='); equals != std::string::npos) {
      value = flag.substr(equals + 1);
      flag.resize(equals);
    } else if (index + 1 < t_arguments.size()) {
      value = t_arguments[++index];
    } else {
      throw std::invalid_argument(flag + " needs a value");
    }

    if (flag == "--topic") {
      options.topic = value;
    } else if (flag == "--rtsp") {
      options.rtsp = value;
    } else if (flag == "--fps") {
      options.fps = ToRate(value, flag);
    } else if (flag == "--encoder") {
      options.encoder = value;
    } else if (flag == "--bitrate") {
      options.bitrate = value;
    } else if (flag == "--depth-min") {
      options.depth_min_m = ToNumber(value, flag);
    } else if (flag == "--depth-max") {
      options.depth_max_m = ToNumber(value, flag);
    } else {
      throw std::invalid_argument("unknown argument '" + flag + "'");
    }
  }

  if (options.topic.empty()) {
    throw std::invalid_argument("--topic is required");
  }
  if (options.rtsp.empty()) {
    throw std::invalid_argument("--rtsp is required");
  }
  if (options.encoder.empty() || options.bitrate.empty()) {
    throw std::invalid_argument("the encoder and the bitrate cannot be empty");
  }
  if (options.depth_min_m < 0.0 || options.depth_max_m <= options.depth_min_m) {
    throw std::invalid_argument("--depth-max must be greater than --depth-min, and neither below zero");
  }
  return options;
}

std::string StreamUsage() {
  return "usage: hexapod_stream_node --topic TOPIC --rtsp URL [--fps N] [--encoder NAME]\n"
         "                           [--bitrate RATE] [--depth-min METRES] [--depth-max METRES]\n";
}

std::string StreamNodeName(const std::string& t_rtsp) {
  // What follows the last slash, without a query: "color" of ".../color?x=1".
  // The query goes first, because it may hold a slash of its own.
  const std::string address = t_rtsp.substr(0, t_rtsp.find('?'));
  const auto slash = address.find_last_of('/');
  const std::string path = slash == std::string::npos ? address : address.substr(slash + 1);
  std::string name{"stream_"};
  for (const char character : path) {
    const bool letter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
    const bool digit = character >= '0' && character <= '9';
    name.push_back(letter || digit ? character : '_');
  }
  return path.empty() ? std::string{"stream_topic"} : name;
}

}  // namespace hexapod::perception
