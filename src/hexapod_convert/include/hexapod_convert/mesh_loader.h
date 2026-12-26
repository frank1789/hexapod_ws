/**
 * @file mesh_loader.h
 * @brief Reads a mesh file into triangles.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_CONVERT_MESH_LOADER_H_
#define HEXAPOD_CONVERT_MESH_LOADER_H_

#include <Eigen/Core>
#include <filesystem>

#include "hexapod_convert/mesh.h"

namespace hexapod::convert {

/**
 * @brief Every triangle of a mesh file, in the frame a URDF `<mesh>` places it in.
 *
 * The transforms of the nodes inside the file are applied, then `t_scale`. The up axis a
 * COLLADA file declares is ignored, as RViz ignores it, so the numbers are those the model is
 * displayed with. Lines and points are left out.
 *
 * @throws std::runtime_error if the file cannot be read or holds no triangle.
 */
[[nodiscard]] TriangleMesh LoadMesh(const std::filesystem::path& t_file,
                                    const Eigen::Vector3d& t_scale = Eigen::Vector3d::Ones());

}  // namespace hexapod::convert

#endif  // HEXAPOD_CONVERT_MESH_LOADER_H_
