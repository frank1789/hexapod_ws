/**
 * @file exterior.h
 * @brief Finds the air outside of a building.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_EXTERIOR_H_
#define HEXAPOD_VOXEL_EXTERIOR_H_

#include <cstdint>

#include "hexapod_voxel/grid.h"

namespace hexapod::voxel {

/**
 * @brief The air that can be reached from beyond the grid without leaking through gaps.
 *
 * Everything beyond the grid counts as outside. The solids are thickened by
 * t_thickness voxels on every side, the outside is flooded, and what was flooded
 * is grown back by as much, up to the real walls. A gap up to 2 · t_thickness
 * voxels wide lets nothing through.
 *
 * @throws std::invalid_argument if t_thickness is negative
 */
Mask FindExterior(const Mask& t_solid, std::int32_t t_thickness);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_EXTERIOR_H_
