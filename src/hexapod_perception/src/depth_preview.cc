/**
 * @file depth_preview.cc
 * @brief A picture of the depth sensor made small enough for a viewer on a slow link.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/depth_preview.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>

namespace hexapod::perception {

namespace {

constexpr std::size_t kBytesInDepthPixel{2};
constexpr std::size_t kBytesInGreyPixel{1};

std::size_t BytesInPixel(const std::string_view t_encoding) {
  if (t_encoding == "16UC1") {
    return kBytesInDepthPixel;
  }
  if (t_encoding == "mono8") {
    return kBytesInGreyPixel;
  }
  throw std::invalid_argument("the picture is " + std::string{t_encoding} + ", expected 16UC1 or mono8");
}

}  // namespace

PreviewShape Decimate(const PictureView& t_picture, const std::size_t t_factor, std::vector<std::uint8_t>& t_out) {
  if (t_factor == 0) {
    throw std::invalid_argument("a picture cannot be decimated by 0");
  }
  const std::size_t bytes_in_pixel = BytesInPixel(t_picture.encoding);
  if (t_picture.big_endian) {
    throw std::invalid_argument("the picture is big-endian, which is not handled");
  }
  if (t_picture.width == 0 || t_picture.height == 0) {
    throw std::invalid_argument("the picture has no pixels");
  }
  if (t_picture.step < t_picture.width * bytes_in_pixel) {
    throw std::invalid_argument("a row of the picture is shorter than its pixels");
  }
  if (t_picture.data.size() < t_picture.step * t_picture.height) {
    throw std::invalid_argument("the picture is shorter than its rows");
  }

  // Rounded up, so a picture smaller than the factor still keeps a pixel.
  const PreviewShape shape{.width = (t_picture.width + t_factor - 1) / t_factor,
                           .height = (t_picture.height + t_factor - 1) / t_factor,
                           .step = ((t_picture.width + t_factor - 1) / t_factor) * bytes_in_pixel};
  t_out.resize(shape.step * shape.height);
  auto out = t_out.begin();
  for (std::size_t row = 0; row < t_picture.height; row += t_factor) {
    const auto pixels = t_picture.data.subspan(row * t_picture.step, t_picture.width * bytes_in_pixel);
    for (std::size_t column = 0; column < t_picture.width; column += t_factor) {
      out = std::ranges::copy(pixels.subspan(column * bytes_in_pixel, bytes_in_pixel), out).out;
    }
  }
  return shape;
}

RateGate::RateGate(const double t_rate_hz) : period_{} {
  if (!std::isfinite(t_rate_hz) || t_rate_hz <= 0.0) {
    throw std::invalid_argument("the rate of the preview must be above zero");
  }
  period_ = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>{1.0 / t_rate_hz});
}

bool RateGate::Pass(const Clock::time_point t_now) {
  if (last_ && t_now - *last_ < period_) {
    return false;
  }
  last_ = t_now;
  return true;
}

}  // namespace hexapod::perception
