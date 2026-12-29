/**
 * @file cleanup.cc
 * @brief Implementation of the clean-up.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/cleanup.h"

#include <algorithm>
#include <cstdint>
#include <vector>

#include "hexapod_voxel/morphology.h"

namespace hexapod::voxel {

namespace {

/** @brief Whether a run along x touches the edge of a grid of this size. */
bool AtTheEdge(const Run& t_run, const Cell& t_size) {
  const auto width = static_cast<std::size_t>(t_size[0]);
  const auto depth = static_cast<std::size_t>(t_size[1]);
  const auto height = static_cast<std::size_t>(t_size[2]);
  const std::size_t column = t_run.begin % width;
  const std::size_t row = t_run.begin / width % depth;
  const std::size_t layer = t_run.begin / width / depth;
  return column == 0 || column + t_run.length == width || row == 0 || row + 1 == depth || layer == 0 ||
         layer + 1 == height;
}

/** @brief Turn over every group of at most t_max_voxels that hold t_value. */
std::size_t Flip(Mask& t_mask, std::uint8_t t_value, std::size_t t_max_voxels, bool t_enclosed_only) {
  if (t_max_voxels == 0) {
    return 0;
  }
  Mask visited{t_mask.size()};
  std::size_t flipped = 0;
  std::vector<Run> runs;
  for (std::size_t start = 0; start < t_mask.count(); ++start) {
    if (t_mask.values()[start] != t_value || visited.values()[start] != 0) {
      continue;
    }
    runs.clear();
    std::size_t voxels = 0;
    bool leave = false;
    Spread(t_mask, t_value, start, visited, [&](const Run& t_run) {
      voxels += t_run.length;
      leave = leave || voxels > t_max_voxels || (t_enclosed_only && AtTheEdge(t_run, t_mask.size()));
      if (!leave) {
        runs.push_back(t_run);
      }
    });
    if (leave) {
      continue;
    }
    for (const Run& run : runs) {
      const auto first = t_mask.values().begin() + static_cast<std::ptrdiff_t>(run.begin);
      std::fill_n(first, run.length, static_cast<std::uint8_t>(1 - t_value));
    }
    flipped += voxels;
  }
  return flipped;
}

}  // namespace

std::size_t RemoveIslands(Mask& t_solid, std::size_t t_max_voxels) { return Flip(t_solid, 1, t_max_voxels, false); }

std::size_t FillHoles(Mask& t_solid, std::size_t t_max_voxels) { return Flip(t_solid, 0, t_max_voxels, true); }

}  // namespace hexapod::voxel
