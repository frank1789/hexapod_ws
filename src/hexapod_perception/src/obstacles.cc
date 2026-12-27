/**
 * @file obstacles.cc
 * @brief The nearest things in each part of a depth picture.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/obstacles.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>

namespace hexapod::perception {

namespace {

constexpr double kMillimetresInMetre{1000.0};
constexpr std::size_t kBytesInDepthPixel{2};
constexpr unsigned kBitsInByte{8};
/** @brief One more than a pixel can hold: with this limit every pixel that has data is near. */
constexpr double kBeyondEveryPixel{static_cast<double>(std::numeric_limits<std::uint16_t>::max()) + 1.0};

/** @brief The first whole millimetre at or beyond the distance, which no near pixel reaches. */
std::uint32_t LimitInMillimetres(const double t_distance_m) {
  if (!std::isfinite(t_distance_m) || t_distance_m <= 0.0) {
    throw std::invalid_argument("the distance of an obstacle must be above zero");
  }
  return static_cast<std::uint32_t>(std::min(std::ceil(t_distance_m * kMillimetresInMetre), kBeyondEveryPixel));
}

void CheckDepthPicture(const PictureView& t_picture) {
  if (t_picture.encoding != "16UC1") {
    throw std::invalid_argument("the picture is " + std::string{t_picture.encoding} + ", expected 16UC1");
  }
  if (t_picture.big_endian) {
    throw std::invalid_argument("the picture is big-endian, which is not handled");
  }
  if (t_picture.step < t_picture.width * kBytesInDepthPixel) {
    throw std::invalid_argument("a row of the depth picture is shorter than its pixels");
  }
  if (t_picture.data.size() < t_picture.step * t_picture.height) {
    throw std::invalid_argument("the depth picture is shorter than its rows");
  }
}

/** @brief The distances of a cell that are data and below the limit, in no order. */
void CollectNear(const PictureView& t_picture, const Obstacle& t_cell, const std::uint32_t t_limit_mm,
                 std::vector<std::uint16_t>& t_near) {
  t_near.clear();
  for (std::size_t row = t_cell.y; row < t_cell.y + t_cell.height; ++row) {
    const auto pixels =
        t_picture.data.subspan(row * t_picture.step + t_cell.x * kBytesInDepthPixel, t_cell.width * kBytesInDepthPixel);
    for (std::size_t byte = 0; byte < pixels.size(); byte += kBytesInDepthPixel) {
      const auto millimetres =
          static_cast<std::uint16_t>(pixels[byte] | static_cast<unsigned>(pixels[byte + 1]) << kBitsInByte);
      // Zero is a pixel the camera could not resolve, not a thing at no distance.
      if (millimetres != 0 && millimetres < t_limit_mm) {
        t_near.push_back(millimetres);
      }
    }
  }
}

}  // namespace

ObstacleGrid::ObstacleGrid(const ObstacleSettings& t_settings)
    : columns_{t_settings.columns},
      rows_{t_settings.rows},
      fraction_{t_settings.fraction},
      limit_mm_{LimitInMillimetres(t_settings.distance_m)} {
  if (columns_ == 0 || rows_ == 0) {
    throw std::invalid_argument("the grid of the obstacles needs at least one column and one row");
  }
  // Asked this way round so that a NaN, which is neither, fails too.
  if (const bool usable = fraction_ > 0.0 && fraction_ <= 1.0; !usable) {
    throw std::invalid_argument("the fraction of an obstacle must be above 0 and at most 1");
  }
}

std::vector<Obstacle> ObstacleGrid::Find(const PictureView& t_picture) {
  CheckDepthPicture(t_picture);
  if (columns_ > t_picture.width || rows_ > t_picture.height) {
    throw std::invalid_argument("the grid of the obstacles has more cells than the picture has pixels");
  }

  std::vector<Obstacle> found;
  for (std::size_t row = 0; row < rows_; ++row) {
    for (std::size_t column = 0; column < columns_; ++column) {
      // Each edge is rounded down on its own, so the cells of a picture the
      // grid does not divide differ by a pixel and still cover all of it.
      const std::size_t left = column * t_picture.width / columns_;
      const std::size_t top = row * t_picture.height / rows_;
      Obstacle cell{.x = left,
                    .y = top,
                    .width = (column + 1) * t_picture.width / columns_ - left,
                    .height = (row + 1) * t_picture.height / rows_ - top,
                    .distance_m = 0.0};
      CollectNear(t_picture, cell, limit_mm_, near_);

      // Rounded up: a share of 0.1 of 15 pixels is 2 of them, never 1.5. It
      // is at least 1, because a cell has a pixel and the fraction is above 0.
      const auto needed =
          static_cast<std::size_t>(std::ceil(fraction_ * static_cast<double>(cell.width * cell.height)));
      if (near_.size() < needed) {
        continue;
      }
      const auto completing = std::next(near_.begin(), static_cast<std::ptrdiff_t>(needed - 1));
      std::ranges::nth_element(near_, completing);
      cell.distance_m = static_cast<double>(*completing) / kMillimetresInMetre;
      found.push_back(cell);
    }
  }
  return found;
}

ObstacleFields ToFields(const std::span<const Obstacle> t_obstacles) {
  ObstacleFields fields;
  fields.x.reserve(t_obstacles.size());
  fields.y.reserve(t_obstacles.size());
  fields.width.reserve(t_obstacles.size());
  fields.height.reserve(t_obstacles.size());
  fields.distance_m.reserve(t_obstacles.size());
  for (const Obstacle& obstacle : t_obstacles) {
    fields.x.push_back(static_cast<std::uint32_t>(obstacle.x));
    fields.y.push_back(static_cast<std::uint32_t>(obstacle.y));
    fields.width.push_back(static_cast<std::uint32_t>(obstacle.width));
    fields.height.push_back(static_cast<std::uint32_t>(obstacle.height));
    fields.distance_m.push_back(static_cast<float>(obstacle.distance_m));
  }
  return fields;
}

}  // namespace hexapod::perception
