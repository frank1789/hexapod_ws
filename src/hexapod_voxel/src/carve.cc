/**
 * @file carve.cc
 * @brief Implementation of the carve.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/carve.h"

#include <cmath>
#include <cstdint>
#include <format>
#include <stdexcept>

#include "hexapod_voxel/morphology.h"

namespace hexapod::voxel {

Cell CapsuleReach(double t_radius, double t_height, double t_voxel, UpAxis t_up) {
  if (!std::isfinite(t_radius) || t_radius <= 0.0 || !std::isfinite(t_height) || t_height <= 0.0) {
    throw std::invalid_argument("the radius and the height of the capsule have to be above zero and finite");
  }
  const std::int32_t across = VoxelsIn(t_radius, t_voxel);
  const std::int32_t upright = VoxelsIn(t_height / 2.0, t_voxel);
  if (t_up == UpAxis::kPlusZ) {
    return {across, across, upright};
  }
  return {across, upright, across};
}

Mask Carve(const Mask& t_solid, const Cell& t_seed, const Cell& t_reach) {
  if (!Contains(t_solid.size(), t_seed)) {
    throw std::invalid_argument("the seed is outside of the grid");
  }
  if (t_solid.At(t_seed) != 0) {
    throw std::invalid_argument("the seed is in solid space");
  }
  Mask space = Dilate(t_solid, t_reach, Beyond::kSet);
  if (space.At(t_seed) != 0) {
    throw std::invalid_argument(
        std::format("the capsule does not fit at the seed: it needs {}, {} and {} free voxels on both sides along x, "
                    "y and z",
                    t_reach[0], t_reach[1], t_reach[2]));
  }
  space = Reachable(space, space.IndexOf(t_seed));
  return Dilate(space, t_reach, Beyond::kUnset);
}

}  // namespace hexapod::voxel
