/**
 * @file shapes.h
 * @brief Closed meshes whose mass properties are known in closed form.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_CONVERT_TEST_SHAPES_H_
#define HEXAPOD_CONVERT_TEST_SHAPES_H_

#include <array>
#include <cstdint>

#include "hexapod_convert/mesh.h"

namespace hexapod::convert::testing {

/** @brief A box from `t_corner` to `t_corner + t_size`, its triangles facing outwards. */
inline TriangleMesh Box(const Eigen::Vector3d& t_size, const Eigen::Vector3d& t_corner = Eigen::Vector3d::Zero()) {
  TriangleMesh mesh;
  for (std::uint32_t index = 0; index < 8; ++index) {
    mesh.points.emplace_back(t_corner.x() + ((index & 1U) != 0U ? t_size.x() : 0.0),
                             t_corner.y() + ((index & 2U) != 0U ? t_size.y() : 0.0),
                             t_corner.z() + ((index & 4U) != 0U ? t_size.z() : 0.0));
  }
  // Each face anticlockwise seen from outside; point index = x + 2y + 4z.
  constexpr std::array<std::array<std::uint32_t, 4>, 6> kFaces{
      {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}}};
  for (const auto& face : kFaces) {
    mesh.triangles.push_back({face[0], face[1], face[2]});
    mesh.triangles.push_back({face[0], face[2], face[3]});
  }
  return mesh;
}

}  // namespace hexapod::convert::testing

#endif  // HEXAPOD_CONVERT_TEST_SHAPES_H_
