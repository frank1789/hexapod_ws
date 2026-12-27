/**
 * @file frame.cc
 * @brief A picture from a topic, turned into the bytes ffmpeg reads.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/frame.h"

#include <algorithm>
#include <stdexcept>

namespace hexapod::perception {

namespace {

constexpr std::size_t kBytesInColourPixel{3};

}  // namespace

FrameConverter::FrameConverter(const double t_depth_min_m, const double t_depth_max_m)
    : heatmap_{t_depth_min_m, t_depth_max_m} {}

Frame FrameConverter::Convert(const PictureView& t_picture) {
  if (t_picture.big_endian) {
    throw std::invalid_argument("the picture is big-endian, which is not handled");
  }
  if (t_picture.width == 0 || t_picture.height == 0) {
    throw std::invalid_argument("the picture has no pixels");
  }

  if (t_picture.encoding == "16UC1") {
    heatmap_.Draw(t_picture.data, t_picture.width, t_picture.height, t_picture.step, buffer_);
    return {.bytes = buffer_, .pixel_format = "bgr24"};
  }

  if (t_picture.encoding != "rgb8") {
    throw std::invalid_argument("the picture is " + std::string{t_picture.encoding} + ", expected rgb8 or 16UC1");
  }
  const std::size_t row_bytes = t_picture.width * kBytesInColourPixel;
  if (t_picture.step < row_bytes) {
    throw std::invalid_argument("a row of the colour picture is shorter than its pixels");
  }
  if (t_picture.data.size() < t_picture.step * t_picture.height) {
    throw std::invalid_argument("the colour picture is shorter than its rows");
  }
  if (t_picture.step == row_bytes) {
    return {.bytes = t_picture.data.first(row_bytes * t_picture.height), .pixel_format = "rgb24"};
  }

  // Padded rows: reading on the width alone would shear the picture without
  // ever failing, so the padding is dropped row by row.
  buffer_.resize(row_bytes * t_picture.height);
  auto out = buffer_.begin();
  for (std::size_t row = 0; row < t_picture.height; ++row) {
    out = std::ranges::copy(t_picture.data.subspan(row * t_picture.step, row_bytes), out).out;
  }
  return {.bytes = buffer_, .pixel_format = "rgb24"};
}

}  // namespace hexapod::perception
