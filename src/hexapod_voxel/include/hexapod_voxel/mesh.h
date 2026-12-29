/**
 * @file mesh.h
 * @brief Turns the border of the free space into triangles.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_MESH_H_
#define HEXAPOD_VOXEL_MESH_H_

#include <array>
#include <cstdint>
#include <vector>

#include "hexapod_voxel/grid.h"

namespace hexapod::voxel {

/** @brief Triangles in the frame of the splat, in metres. */
struct TriangleMesh {
  std::vector<std::array<float, 3>> vertices;
  /** @brief Three for each triangle, counter-clockwise when seen from the free space. */
  std::vector<std::uint32_t> indices;
};

/**
 * @brief The shell of the free space, in two parts that together have no gap.
 *
 * Where the free space ends at something the splat shows, the face is seen.
 * Elsewhere it is invented: the space goes on, or nobody knows, but the capsule
 * could not. A floor made of invented faces is not a floor.
 */
struct CollisionMesh {
  TriangleMesh seen;
  TriangleMesh invented;
};

/**
 * @brief Mesh the faces between free voxels and all others, merged into rectangles.
 *
 * Beyond the grid is not free and not seen. Rectangles may meet with a corner of
 * one in the middle of an edge of the other.
 *
 * @param t_free the result of the carve
 * @param t_seen the voxels made solid by density
 * @throws std::invalid_argument if the sizes of the three do not agree
 */
CollisionMesh BuildMesh(const Mask& t_free, const Mask& t_seen, const GridFrame& t_frame);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_MESH_H_
