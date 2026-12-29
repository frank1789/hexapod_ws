/**
 * @file carve.h
 * @brief Finds the space the robot can get to, and the room it needs for that.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_CARVE_H_
#define HEXAPOD_VOXEL_CARVE_H_

#include "hexapod_voxel/grid.h"

namespace hexapod::voxel {

/**
 * @brief How many voxels a capsule reaches out from the one its centre is in.
 *
 * Rounded up along each axis. The shape used is the box around the capsule, as in
 * splat-transform: it errs towards not fitting. The corner of the box is 1.41
 * radii from the centre.
 *
 * @throws std::invalid_argument if a length is not above zero and finite
 */
Cell CapsuleReach(double t_radius, double t_height, double t_voxel, UpAxis t_up);

/**
 * @brief The space covered by a capsule that goes wherever it fits, beginning at a seed.
 *
 * Beyond the grid counts as solid. Everything not in the result is to be
 * treated as solid, also the air of gaps the capsule does not fit into.
 *
 * @param t_seed the voxel the centre of the capsule starts in
 * @param t_reach from @ref CapsuleReach
 * @throws std::invalid_argument if the seed is outside of the grid or in a solid
 * voxel, or if the capsule does not fit there
 */
Mask Carve(const Mask& t_solid, const Cell& t_seed, const Cell& t_reach);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_CARVE_H_
