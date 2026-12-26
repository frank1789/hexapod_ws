/**
 * @file mesh.h
 * @brief A triangle mesh, and the solid it encloses.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_CONVERT_MESH_H_
#define HEXAPOD_CONVERT_MESH_H_

#include <Eigen/Core>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "hexapod_convert/mass_properties.h"

namespace hexapod::convert {

/** @brief Points in metres and the triangles between them, wound anticlockwise seen from outside. */
struct TriangleMesh {
  std::vector<Eigen::Vector3d> points;
  std::vector<std::array<std::uint32_t, 3>> triangles;
};

/** @brief Points closer than this, in metres, are one point. */
inline constexpr double kWeldTolerance{1e-6};

/**
 * @brief The same surface with coincident points merged and collapsed triangles dropped.
 *
 * Exporters repeat a point once per normal or texture coordinate, so a surface that is closed
 * to the eye arrives as loose patches.
 */
[[nodiscard]] TriangleMesh Welded(const TriangleMesh& t_mesh, double t_tolerance = kWeldTolerance);

/**
 * @brief Edges that are not walked once in each direction. Zero on a closed, oriented surface.
 *
 * Expects a welded mesh.
 */
[[nodiscard]] std::size_t UnmatchedEdges(const TriangleMesh& t_mesh);

/** @brief Volume enclosed by a closed, oriented surface, in cubic metres. Expects a welded mesh. */
[[nodiscard]] double Volume(const TriangleMesh& t_mesh);

/**
 * @brief The solid of uniform `t_density`, in kg/m³, that the surface encloses.
 *
 * Welds the mesh first.
 *
 * @param t_open_edges_allowed how many unmatched edges to put up with. A hole lets the
 *        result depend on where the origin is, by the area of the hole times its distance
 *        over three: tolerable for a pinhole in a modelled part, and never by default.
 * @throws std::runtime_error if the surface is more open than allowed, inside out or
 *         encloses nothing: its volume would mean nothing.
 */
[[nodiscard]] MassProperties SolidOf(const TriangleMesh& t_mesh, double t_density,
                                     std::size_t t_open_edges_allowed = 0);

}  // namespace hexapod::convert

#endif  // HEXAPOD_CONVERT_MESH_H_
