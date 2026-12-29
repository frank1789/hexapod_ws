/**
 * @file morphology.cc
 * @brief Implementation of thickening and spreading.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/morphology.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace hexapod::voxel {

namespace {

/** @brief The voxels along one axis, as steps through the values of a grid. */
struct Lines {
  /** @brief From a voxel to the next along the axis, and how many lines lie side by side. */
  std::size_t stride;
  std::size_t length;
};

/**
 * @brief Set in t_to whatever has a set voxel of t_from at most t_reach before it.
 *
 * Walks all lines that lie side by side together, so that memory is read in order
 * along every axis. Backwards, "before" is on the other side.
 */
void Smear(const Mask& t_from, Mask& t_to, const Lines& t_lines, std::int32_t t_reach, Beyond t_beyond,
           bool t_backwards) {
  const std::vector<std::uint8_t>& from = t_from.values();
  std::vector<std::uint8_t>& into = t_to.values();
  std::vector<std::int32_t> since(t_lines.stride);
  const std::size_t block = t_lines.stride * t_lines.length;
  for (std::size_t start = 0; start < from.size(); start += block) {
    // How many voxels ago a set one was passed. Never more than reach + 1.
    std::ranges::fill(since, t_beyond == Beyond::kSet ? 0 : t_reach + 1);
    for (std::size_t step = 0; step < t_lines.length; ++step) {
      const std::size_t row = start + (t_lines.stride * (t_backwards ? t_lines.length - 1 - step : step));
      for (std::size_t line = 0; line < t_lines.stride; ++line) {
        const std::int32_t passed = from[row + line] != 0 ? 0 : std::min(since[line], t_reach) + 1;
        since[line] = passed;
        into[row + line] |= static_cast<std::uint8_t>(passed <= t_reach ? 1 : 0);
      }
    }
  }
}

}  // namespace

Mask Dilate(const Mask& t_mask, const Cell& t_reach, Beyond t_beyond) {
  Mask mask = t_mask;
  std::size_t stride = 1;
  for (std::size_t axis = 0; axis < t_reach.size(); ++axis) {
    const std::int32_t reach = t_reach.at(axis);
    if (reach < 0) {
      throw std::invalid_argument("a mask cannot be thickened by less than nothing");
    }
    const Lines lines{.stride = stride, .length = static_cast<std::size_t>(t_mask.size().at(axis))};
    if (reach > 0) {
      Mask thick{mask.size()};
      Smear(mask, thick, lines, reach, t_beyond, false);
      Smear(mask, thick, lines, reach, t_beyond, true);
      mask = std::move(thick);
    }
    stride *= lines.length;
  }
  return mask;
}

Mask Reachable(const Mask& t_blocked, std::size_t t_start) {
  Mask reached{t_blocked.size()};
  Spread(t_blocked, 0, t_start, reached, [](const Run&) {});
  return reached;
}

}  // namespace hexapod::voxel
