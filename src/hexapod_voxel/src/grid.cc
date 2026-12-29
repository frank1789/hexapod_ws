/**
 * @file grid.cc
 * @brief Implementation of the grid and its place in the splat.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/grid.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>

namespace hexapod::voxel {

namespace {

// Binary fractions are off by a little: 0.3 / 0.1 is below 3. A border this near
// to a whole number of voxels, in voxels, is on it.
constexpr double kOnTheLattice{1e-6};

std::int32_t ToVoxels(double t_count) {
  // One bit is kept free, so that a first voxel plus a size still fits.
  constexpr double kLimit{std::numeric_limits<std::int32_t>::max() / 2.0};
  if (!std::isfinite(t_count) || std::abs(t_count) > kLimit) {
    throw std::invalid_argument("the box is too far away or too large to count in voxels of this size");
  }
  return static_cast<std::int32_t>(t_count);
}

}  // namespace

std::size_t CountOf(const Cell& t_size) {
  std::size_t count = 1;
  for (const std::int32_t along : t_size) {
    count *= static_cast<std::size_t>(along);
  }
  return count;
}

bool Contains(const Cell& t_size, const Cell& t_cell) {
  for (std::size_t axis = 0; axis < t_size.size(); ++axis) {
    if (t_cell.at(axis) < 0 || t_cell.at(axis) >= t_size.at(axis)) {
      return false;
    }
  }
  return true;
}

std::int32_t VoxelsIn(double t_length, double t_voxel) {
  const double voxels = std::ceil((t_length / t_voxel) - kOnTheLattice);
  // Such a reach passes any grid there is memory for.
  if (!std::isfinite(voxels) || t_length < 0.0 || voxels > std::numeric_limits<std::int16_t>::max()) {
    throw std::invalid_argument(std::format("a length of {} m cannot be counted in voxels of {} m", t_length, t_voxel));
  }
  return static_cast<std::int32_t>(voxels);
}

GridFrame GridFrame::Covering(const Box& t_box, double t_voxel, std::uint64_t t_max_voxels) {
  if (!std::isfinite(t_voxel) || t_voxel <= 0.0) {
    throw std::invalid_argument(std::format("the voxel size has to be above zero, not {}", t_voxel));
  }
  GridFrame frame{.voxel = t_voxel};
  double count = 1.0;
  for (std::size_t axis = 0; axis < frame.size.size(); ++axis) {
    const double low = t_box.min.at(axis);
    const double high = t_box.max.at(axis);
    if (!std::isfinite(low) || !std::isfinite(high) || low >= high) {
      throw std::invalid_argument(std::format("the box is empty from {} to {} on axis {}", low, high, axis));
    }
    const std::int32_t first = ToVoxels(std::floor((low / t_voxel) + kOnTheLattice));
    const std::int32_t last = ToVoxels(std::ceil((high / t_voxel) - kOnTheLattice));
    frame.first.at(axis) = first;
    frame.size.at(axis) = std::max(last - first, 1);
    count *= frame.size.at(axis);
  }
  if (count > static_cast<double>(t_max_voxels)) {
    throw std::invalid_argument(
        std::format("the grid would hold {:.0f} voxels and {} are allowed: give a smaller box or larger voxels", count,
                    t_max_voxels));
  }
  return frame;
}

Cell GridFrame::CellAt(const Vector3& t_point) const {
  Cell cell{};
  for (std::size_t axis = 0; axis < cell.size(); ++axis) {
    cell.at(axis) = ToVoxels(std::floor((t_point.at(axis) / voxel) + kOnTheLattice)) - first.at(axis);
  }
  return cell;
}

Vector3 GridFrame::CornerOf(const Cell& t_cell) const {
  Vector3 corner{};
  for (std::size_t axis = 0; axis < corner.size(); ++axis) {
    corner.at(axis) = (first.at(axis) + t_cell.at(axis)) * voxel;
  }
  return corner;
}

std::size_t CountSet(const Mask& t_mask) {
  return static_cast<std::size_t>(
      std::ranges::count_if(t_mask.values(), [](std::uint8_t t_cell) { return t_cell != 0; }));
}

}  // namespace hexapod::voxel
