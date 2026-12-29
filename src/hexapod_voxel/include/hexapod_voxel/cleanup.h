/**
 * @file cleanup.h
 * @brief Removes specks that float in the air and fills small holes inside solids.
 *
 * Voxels belong together when they share a face.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_CLEANUP_H_
#define HEXAPOD_VOXEL_CLEANUP_H_

#include <cstddef>

#include "hexapod_voxel/grid.h"

namespace hexapod::voxel {

/**
 * @brief Turn into air every connected group of at most t_max_voxels solid voxels.
 * @return how many voxels were removed
 */
std::size_t RemoveIslands(Mask& t_solid, std::size_t t_max_voxels);

/**
 * @brief Turn solid every connected group of at most t_max_voxels air voxels.
 *
 * Only air closed in on all sides: a group that reaches the edge of the grid
 * stays, and so does a hole through a wall, which is part of the air around it.
 *
 * @return how many voxels were filled
 */
std::size_t FillHoles(Mask& t_solid, std::size_t t_max_voxels);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_CLEANUP_H_
