/**
 * @file glb.h
 * @brief Writes the collision mesh as binary glTF 2.0.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_GLB_H_
#define HEXAPOD_VOXEL_GLB_H_

#include <filesystem>
#include <string>

#include "hexapod_voxel/grid.h"
#include "hexapod_voxel/mesh.h"

namespace hexapod::voxel {

/**
 * @brief The bytes of a `.glb` with a mesh and a node named `seen` and one named `invented`.
 *
 * A part without triangles is left out, because glTF has no empty meshes.
 *
 * glTF is in metres with y up. The splat is turned, never mirrored, and x stays x:
 * with z up (x, y, z) becomes (x, z, -y), with y down (x, -y, -z).
 *
 * @throws std::invalid_argument if there is no triangle at all
 * @throws std::length_error if the file would pass the 4 GiB of the format
 */
std::string EncodeGlb(const CollisionMesh& t_mesh, UpAxis t_up);

/** @brief Write those bytes. @throws std::runtime_error also if the file cannot be written */
void WriteGlb(const std::filesystem::path& t_path, const CollisionMesh& t_mesh, UpAxis t_up);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_GLB_H_
