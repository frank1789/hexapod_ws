/**
 * @file depth_alignment.cc
 * @brief The depth picture as the colour camera would have seen it.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/depth_alignment.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

namespace hexapod::perception {

namespace {

constexpr float kMillimetresInMetre{1000.0F};
constexpr std::size_t kPpyInMatrix{5};
constexpr float kHalfAPixel{0.5F};
constexpr std::size_t kBytesInDepthPixel{2};
constexpr unsigned kBitsInByte{8};
constexpr unsigned kLowByte{0xFFU};
constexpr std::uint16_t kFurthest{std::numeric_limits<std::uint16_t>::max()};
/** @brief How far the columns of a rotation may be from length one and a right angle. */
constexpr double kRotationTolerance{1e-3};

std::size_t DividedRoundingUp(const std::size_t t_value, const std::size_t t_factor) {
  return (t_value + t_factor - 1) / t_factor;
}

float CheckedFocalLength(const double t_value) {
  if (!std::isfinite(t_value) || t_value <= 0.0) {
    throw std::invalid_argument("a lens without a focal length: the camera has no calibration for it");
  }
  return static_cast<float>(t_value);
}

float CheckedNumber(const double t_value) {
  if (!std::isfinite(t_value)) {
    throw std::invalid_argument("the calibration has a number that is not finite");
  }
  return static_cast<float>(t_value);
}

/** @brief Where the turn takes one axis of the depth lens: a column of the matrix, which is kept by columns. */
std::array<float, 3> RotatedAxis(const LensExtrinsics& t_extrinsics, const std::size_t t_axis) {
  const auto column = std::span{t_extrinsics.rotation}.subspan(t_axis * 3, 3);
  return {column[0], column[1], column[2]};
}

}  // namespace

LensIntrinsics ReadIntrinsics(const std::size_t t_width, const std::size_t t_height,
                              const std::span<const double, 9> t_k, const std::string_view t_model,
                              const std::span<const double> t_d) {
  if (t_width == 0 || t_height == 0) {
    throw std::invalid_argument("a lens whose picture has no size");
  }
  LensIntrinsics lens{.width = t_width,
                      .height = t_height,
                      .fx = CheckedFocalLength(t_k[0]),
                      .fy = CheckedFocalLength(t_k[4]),
                      .ppx = CheckedNumber(t_k[2]),
                      .ppy = CheckedNumber(t_k[kPpyInMatrix]),
                      .distortion = {}};
  if (t_model != "plumb_bob") {
    throw std::invalid_argument("the distortion model is '" + std::string{t_model} + "', only plumb_bob is known");
  }
  if (!t_d.empty() && t_d.size() != lens.distortion.size()) {
    throw std::invalid_argument("plumb_bob has five coefficients, not " + std::to_string(t_d.size()));
  }
  std::ranges::transform(t_d, lens.distortion.begin(), CheckedNumber);
  return lens;
}

void CheckRectified(const LensIntrinsics& t_depth) {
  if (std::ranges::any_of(t_depth.distortion, [](const float t_value) { return t_value != 0.0F; })) {
    throw std::invalid_argument("the depth lens distorts, and only a rectified depth picture can be aligned");
  }
}

LensExtrinsics ReadExtrinsics(const std::span<const double, 9> t_rotation,
                              const std::span<const double, 3> t_translation) {
  constexpr std::size_t kSide{3};
  LensExtrinsics extrinsics;
  std::ranges::transform(t_rotation, extrinsics.rotation.begin(), CheckedNumber);
  std::ranges::transform(t_translation, extrinsics.translation.begin(), CheckedNumber);
  for (std::size_t first = 0; first < kSide; ++first) {
    for (std::size_t second = first; second < kSide; ++second) {
      double product = 0.0;
      for (std::size_t row = 0; row < kSide; ++row) {
        product += t_rotation[first * kSide + row] * t_rotation[second * kSide + row];
      }
      if (std::abs(product - (first == second ? 1.0 : 0.0)) > kRotationTolerance) {
        throw std::invalid_argument("the extrinsics between the lenses hold no rotation");
      }
    }
  }
  // Two lenses of one camera are never in one place, so this is no measurement: realsense-ros 4.59.2 sends it
  // when librealsense has no extrinsics (tfs.cpp, "using unity as default").
  constexpr LensExtrinsics kPlaceholder{.rotation = {1, 0, 0, 0, 1, 0, 0, 0, 1}, .translation = {}};
  if (extrinsics == kPlaceholder) {
    throw std::invalid_argument(
        "it is the identity, the placeholder the camera node sends when the camera has no calibration between the "
        "lenses");
  }
  return extrinsics;
}

DepthAlignment::DepthAlignment(const LensIntrinsics& t_depth, const LensIntrinsics& t_colour,
                               const LensExtrinsics& t_depth_to_colour, const std::size_t t_decimation)
    : depth_{}, colour_{}, distortion_{t_colour.distortion}, translation_{t_depth_to_colour.translation} {
  if (t_decimation == 0) {
    throw std::invalid_argument("a picture cannot be decimated by 0");
  }
  CheckRectified(t_depth);
  const auto factor = static_cast<float>(t_decimation);
  depth_ = {.width = DividedRoundingUp(t_depth.width, t_decimation),
            .height = DividedRoundingUp(t_depth.height, t_decimation),
            .fx = t_depth.fx / factor,
            .fy = t_depth.fy / factor,
            .ppx = t_depth.ppx / factor,
            .ppy = t_depth.ppy / factor};
  colour_ = {.width = DividedRoundingUp(t_colour.width, t_decimation),
             .height = DividedRoundingUp(t_colour.height, t_decimation)};
  // By the sizes and not by the factor: a picture it does not divide is stretched by a little less.
  const float across = static_cast<float>(colour_.width) / static_cast<float>(t_colour.width);
  const float down = static_cast<float>(colour_.height) / static_cast<float>(t_colour.height);
  colour_.fx = t_colour.fx * across;
  colour_.fy = t_colour.fy * down;
  colour_.ppx = (t_colour.ppx + kHalfAPixel) * across - kHalfAPixel;
  colour_.ppy = (t_colour.ppy + kHalfAPixel) * down - kHalfAPixel;

  // The direction of a corner is R * (x, y, 1). It is a sum of a part of its column and a part of its row,
  // so the turning is done once for each and not for every pixel.
  const Direction right = RotatedAxis(t_depth_to_colour, 0);
  const Direction below = RotatedAxis(t_depth_to_colour, 1);
  const Direction ahead = RotatedAxis(t_depth_to_colour, 2);
  for (std::size_t column = 0; column <= depth_.width; ++column) {
    const float slope = (static_cast<float>(column) - kHalfAPixel - depth_.ppx) / depth_.fx;
    across_.push_back({right[0] * slope, right[1] * slope, right[2] * slope});
  }
  for (std::size_t row = 0; row <= depth_.height; ++row) {
    const float slope = (static_cast<float>(row) - kHalfAPixel - depth_.ppy) / depth_.fy;
    down_.push_back({below[0] * slope + ahead[0], below[1] * slope + ahead[1], below[2] * slope + ahead[2]});
  }
}

DepthAlignment::Place DepthAlignment::Project(const Direction& t_direction, const float t_metres) const {
  // (R * depth + t) / z, with the distance divided out of all three: the same place, and no rounding of
  // it when the two cameras are one.
  const float ahead = t_direction[2] + translation_[2] / t_metres;
  if (ahead <= 0.0F) {
    // Behind the colour camera, where the source would draw it mirrored.
    constexpr float kNowhere{-std::numeric_limits<float>::infinity()};
    return {.x = kNowhere, .y = kNowhere};
  }
  float across = (t_direction[0] + translation_[0] / t_metres) / ahead;
  float down = (t_direction[1] + translation_[1] / t_metres) / ahead;

  // rs2_project_point_to_pixel for RS2_DISTORTION_INVERSE_BROWN_CONRADY, the model of the colour lens.
  const auto& [k1, k2, p1, p2, k3] = distortion_;
  const float squared = across * across + down * down;
  const float stretch = 1.0F + ((k3 * squared + k2) * squared + k1) * squared;
  across *= stretch;
  down *= stretch;
  const float distorted_x = across + 2.0F * p1 * across * down + p2 * (squared + 2.0F * across * across);
  const float distorted_y = down + 2.0F * p2 * across * down + p1 * (squared + 2.0F * down * down);
  return {.x = distorted_x * colour_.fx + colour_.ppx, .y = distorted_y * colour_.fy + colour_.ppy};
}

void DepthAlignment::Fill(const Place& t_first, const Place& t_last, const std::uint16_t t_millimetres,
                          const std::uint32_t t_source) {
  const float left = t_first.x + kHalfAPixel;
  const float top = t_first.y + kHalfAPixel;
  const float right = t_last.x + kHalfAPixel;
  const float bottom = t_last.y + kHalfAPixel;
  // Asked of the fractions, because one of no pixel at all may not be cast. What is above -1 is cut to
  // pixel 0, as the cast of the source does. Asked this way round so that a NaN leaves the picture too.
  const bool inside = left > -1.0F && top > -1.0F && right > -1.0F && bottom > -1.0F &&
                      left < static_cast<float>(colour_.width) && top < static_cast<float>(colour_.height) &&
                      right < static_cast<float>(colour_.width) && bottom < static_cast<float>(colour_.height);
  if (!inside) {
    return;
  }
  const auto last_column = static_cast<std::size_t>(std::max(right, 0.0F));
  const auto last_row = static_cast<std::size_t>(std::max(bottom, 0.0F));
  for (auto row = static_cast<std::size_t>(std::max(top, 0.0F)); row <= last_row; ++row) {
    for (auto column = static_cast<std::size_t>(std::max(left, 0.0F)); column <= last_column; ++column) {
      const std::size_t place = row * colour_.width + column;
      if (t_millimetres < nearest_[place]) {
        nearest_[place] = t_millimetres;
        source_[place] = t_source;
      }
    }
  }
}

PreviewShape DepthAlignment::Align(const PictureView& t_depth, std::vector<std::uint8_t>& t_out) {
  if (t_depth.encoding != "16UC1" || t_depth.big_endian) {
    throw std::invalid_argument("the picture to align is not little-endian 16UC1");
  }
  if (t_depth.width != depth_.width || t_depth.height != depth_.height) {
    throw std::invalid_argument("the depth picture is " + std::to_string(t_depth.width) + "x" +
                                std::to_string(t_depth.height) + ", and its lens gives " +
                                std::to_string(depth_.width) + "x" + std::to_string(depth_.height));
  }
  if (t_depth.step < t_depth.width * kBytesInDepthPixel || t_depth.data.size() < t_depth.step * t_depth.height) {
    throw std::invalid_argument("the depth picture is shorter than its rows");
  }

  // Nothing yet is further than anything: the nearer of two is then one comparison, and the last pixel value
  // of 16 bits, 65.5 m, stands for no data at the end.
  nearest_.assign(colour_.width * colour_.height, kFurthest);
  source_.resize(nearest_.size());
  const auto towards = [this](const std::size_t t_column, const std::size_t t_row) {
    const Direction& across = across_[t_column];
    const Direction& down = down_[t_row];
    return Direction{across[0] + down[0], across[1] + down[1], across[2] + down[2]};
  };
  for (std::size_t row = 0; row < depth_.height; ++row) {
    const auto pixels = t_depth.data.subspan(row * t_depth.step, depth_.width * kBytesInDepthPixel);
    for (std::size_t column = 0; column < depth_.width; ++column) {
      const auto millimetres =
          static_cast<std::uint16_t>(pixels[column * kBytesInDepthPixel] |
                                     static_cast<unsigned>(pixels[column * kBytesInDepthPixel + 1]) << kBitsInByte);
      if (millimetres == 0) {
        continue;
      }
      const float metres = static_cast<float>(millimetres) / kMillimetresInMetre;
      Fill(Project(towards(column, row), metres), Project(towards(column + 1, row + 1), metres), millimetres,
           static_cast<std::uint32_t>(row * depth_.width + column));
    }
  }

  const PreviewShape shape{
      .width = colour_.width, .height = colour_.height, .step = colour_.width * kBytesInDepthPixel};
  t_out.resize(shape.step * shape.height);
  auto out = t_out.begin();
  for (const std::uint16_t nearest : nearest_) {
    const std::uint16_t millimetres = nearest == kFurthest ? std::uint16_t{0} : nearest;
    *out++ = static_cast<std::uint8_t>(millimetres & kLowByte);
    *out++ = static_cast<std::uint8_t>(millimetres >> kBitsInByte);
  }
  return shape;
}

PreviewShape DepthAlignment::AlignInfrared(const PictureView& t_infrared, std::vector<std::uint8_t>& t_out) const {
  if (nearest_.empty()) {
    throw std::invalid_argument("there is no depth yet that says where the infrared picture lies");
  }
  if (t_infrared.encoding != "mono8") {
    throw std::invalid_argument("the picture to align is not mono8");
  }
  if (t_infrared.width != depth_.width || t_infrared.height != depth_.height) {
    throw std::invalid_argument("the infrared picture is " + std::to_string(t_infrared.width) + "x" +
                                std::to_string(t_infrared.height) + ", and the depth " + std::to_string(depth_.width) +
                                "x" + std::to_string(depth_.height));
  }
  if (t_infrared.step < t_infrared.width || t_infrared.data.size() < t_infrared.step * t_infrared.height) {
    throw std::invalid_argument("the infrared picture is shorter than its rows");
  }
  const PreviewShape shape{
      .width = colour_.width, .height = colour_.height, .step = colour_.width * kNoPlaceColour.size()};
  t_out.resize(shape.step * shape.height);
  auto out = t_out.begin();
  for (std::size_t place = 0; place < nearest_.size(); ++place) {
    Bgr pixel = kNoPlaceColour;
    if (nearest_[place] != kFurthest) {
      const std::size_t source = source_[place];
      pixel.fill(t_infrared.data[source / depth_.width * t_infrared.step + source % depth_.width]);
    }
    out = std::ranges::copy(pixel, out).out;
  }
  return shape;
}

}  // namespace hexapod::perception
