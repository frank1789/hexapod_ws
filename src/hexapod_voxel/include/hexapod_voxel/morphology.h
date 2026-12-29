/**
 * @file morphology.h
 * @brief Thickens a mask, and spreads through one.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_MORPHOLOGY_H_
#define HEXAPOD_VOXEL_MORPHOLOGY_H_

#include <cstddef>
#include <cstdint>
#include <vector>

#include "hexapod_voxel/grid.h"

namespace hexapod::voxel {

/** @brief What the voxels beyond the edge of the grid count as. */
enum class Beyond { kUnset, kSet };

/**
 * @brief Set every voxel that has a set one within t_reach along x, y and z.
 *
 * The shape is a box, as in splat-transform, not a ball.
 *
 * @throws std::invalid_argument if a reach is negative
 */
Mask Dilate(const Mask& t_mask, const Cell& t_reach, Beyond t_beyond);

/** @brief Neighbouring voxels along x, from t_begin on. */
struct Run {
  std::size_t begin{};
  std::size_t length{};
};

/**
 * @brief Visit every voxel connected by faces to a start, one run along x at a time.
 *
 * Goes through the voxels of t_mask that hold t_through and are not in
 * t_visited, and marks them there.
 */
template <typename OnRun>
void Spread(const Mask& t_mask, std::uint8_t t_through, std::size_t t_start, Mask& t_visited, const OnRun& t_on_run) {
  const std::vector<std::uint8_t>& cells = t_mask.values();
  std::vector<std::uint8_t>& visited = t_visited.values();
  const auto open = [&](std::size_t t_index) { return cells[t_index] == t_through && visited[t_index] == 0; };
  const auto width = static_cast<std::size_t>(t_mask.size()[0]);
  const std::size_t layer = width * static_cast<std::size_t>(t_mask.size()[1]);

  std::vector<std::size_t> waiting{t_start};
  // Every separate run of open voxels beside this one is a place to go on from.
  const auto look_beside = [&](std::size_t t_begin, std::size_t t_length) {
    bool in_run = false;
    for (std::size_t index = t_begin; index < t_begin + t_length; ++index) {
      const bool is_open = open(index);
      if (is_open && !in_run) {
        waiting.push_back(index);
      }
      in_run = is_open;
    }
  };

  while (!waiting.empty()) {
    const std::size_t from = waiting.back();
    waiting.pop_back();
    if (!open(from)) {
      continue;
    }
    const std::size_t row = from - (from % width);
    std::size_t begin = from;
    while (begin > row && open(begin - 1)) {
      --begin;
    }
    std::size_t end = from + 1;
    while (end < row + width && open(end)) {
      ++end;
    }
    for (std::size_t index = begin; index < end; ++index) {
      visited[index] = 1;
    }
    const std::size_t length = end - begin;
    t_on_run(Run{.begin = begin, .length = length});

    const std::size_t row_in_layer = row % layer;
    if (row_in_layer >= width) {
      look_beside(begin - width, length);
    }
    if (row_in_layer + width < layer) {
      look_beside(begin + width, length);
    }
    if (row >= layer) {
      look_beside(begin - layer, length);
    }
    if (row + layer < cells.size()) {
      look_beside(begin + layer, length);
    }
  }
}

/** @brief The voxels that can be reached from t_start through those that are not blocked. */
Mask Reachable(const Mask& t_blocked, std::size_t t_start);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_MORPHOLOGY_H_
