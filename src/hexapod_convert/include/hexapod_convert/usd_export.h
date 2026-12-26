/**
 * @file usd_export.h
 * @brief Writes a URDF as one USD text layer, with the UsdPhysics schema.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_CONVERT_USD_EXPORT_H_
#define HEXAPOD_CONVERT_USD_EXPORT_H_

#include <Eigen/Core>
#include <Eigen/Geometry>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "hexapod_convert/mass_properties.h"
#include "hexapod_convert/mesh.h"
#include "hexapod_convert/urdf_document.h"

namespace hexapod::convert {

/** @brief What holds the robot in the world. */
enum class Base {
  kFloating,  ///< nothing: a robot that walks
  kFixed,     ///< a fixed joint to the world: a robot on a stand
};

struct UsdOptions {
  Base base{Base::kFloating};
  /** @brief Written into the layer, to say where it comes from. */
  std::string source;
};

/** @brief The layer, and what the reader has to know about it. */
struct UsdExport {
  std::string text;
  std::size_t bodies{0};     ///< links written as rigid bodies
  std::size_t frames{0};     ///< links written as plain transforms
  std::size_t joints{0};     ///< joints written, the one to the world included
  std::size_t meshes{0};     ///< mesh files written, each once
  std::size_t triangles{0};  ///< in those meshes
  std::vector<std::string> warnings;
};

/** @brief Gives the triangles of a mesh shape. Kept apart so the tests need no file. */
using ShapeMeshSource = std::function<TriangleMesh(const Shape&)>;

/**
 * @brief The axis of a joint as UsdPhysics wants it: one of X, Y, Z, and a turn of the frame.
 *
 * `turn` takes the named axis onto the axis the URDF gives, so an axis that points backwards
 * or sideways keeps its direction. Negating the limits instead would flip the sign of every
 * angle sent to the joint.
 */
struct HingeAxis {
  char token{'X'};
  Eigen::Quaterniond turn{Eigen::Quaterniond::Identity()};
};

/** @param t_axis of length one, in the frame of the child link. */
[[nodiscard]] HingeAxis HingeAxisOf(const Eigen::Vector3d& t_axis);

/** @brief An inertia as its three principal moments and the frame they are taken in. */
struct PrincipalInertia {
  Eigen::Vector3d moments{Eigen::Vector3d::Zero()};  ///< ascending
  Eigen::Quaterniond axes{Eigen::Quaterniond::Identity()};
};

/**
 * @brief The principal moments of a symmetric inertia, and a right-handed frame for them.
 *
 * The frame is chosen the same way on every machine: each of its first two axes points
 * towards the positive side of its own largest component.
 */
[[nodiscard]] PrincipalInertia PrincipalInertiaOf(const Eigen::Matrix3d& t_inertia);

/**
 * @brief The URDF as a single self-contained USD text layer.
 *
 * Links become nested `Xform` prims under `Geometry`, each a rigid body with its mass;
 * joints become UsdPhysics joints under `Physics`, with their limits in degrees. Every mesh
 * file is written once, under `Meshes`, and referred to by the shapes that use it. A link
 * without any shape that hangs by `floating` joints alone marks a place and is written as a
 * plain transform.
 *
 * Not carried over: normals and texture coordinates of the meshes, joint dynamics, mimic
 * joints, transmissions and sensors.
 *
 * @throws std::runtime_error if the links do not form one tree, a joint is of a type that has
 *         no UsdPhysics counterpart, a revolute or prismatic joint has no limits, or a link
 *         has a mass no real body can have.
 */
[[nodiscard]] UsdExport ToUsda(const UrdfDocument& t_urdf, const UsdOptions& t_options,
                               const ShapeMeshSource& t_meshes);

}  // namespace hexapod::convert

#endif  // HEXAPOD_CONVERT_USD_EXPORT_H_
