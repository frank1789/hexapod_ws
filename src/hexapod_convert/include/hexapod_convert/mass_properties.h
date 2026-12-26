/**
 * @file mass_properties.h
 * @brief Mass, centre of mass and inertia of a rigid body, and how they add up.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_CONVERT_MASS_PROPERTIES_H_
#define HEXAPOD_CONVERT_MASS_PROPERTIES_H_

#include <Eigen/Core>
#include <optional>
#include <span>
#include <string>

namespace hexapod::convert {

/** @brief Where a frame sits in its parent. Metres. */
struct Pose {
  Eigen::Vector3d translation{Eigen::Vector3d::Zero()};
  Eigen::Matrix3d rotation{Eigen::Matrix3d::Identity()};
};

/**
 * @brief A rigid body as dynamics sees it. Kilograms, metres, kg·m².
 *
 * The inertia is taken about the centre of mass, along the axes of the frame the centre is
 * expressed in.
 */
struct MassProperties {
  double mass{0.0};
  Eigen::Vector3d centre{Eigen::Vector3d::Zero()};
  Eigen::Matrix3d inertia{Eigen::Matrix3d::Zero()};
};

/** @brief The rotation URDF writes as `rpy`: about fixed x, then y, then z. Radians. */
[[nodiscard]] Eigen::Matrix3d RotationFromRpy(const Eigen::Vector3d& t_rpy);

/** @brief The same body, seen from the parent of the frame it was expressed in. */
[[nodiscard]] MassProperties Moved(const MassProperties& t_body, const Pose& t_pose);

/** @brief The same shape with its mass multiplied by `t_factor`. */
[[nodiscard]] MassProperties Scaled(const MassProperties& t_body, double t_factor);

/** @brief Several bodies of one frame welded into one. Nothing at all weighs nothing. */
[[nodiscard]] MassProperties Combined(std::span<const MassProperties> t_bodies);

/** @brief A solid cube of `t_mass` and edge `t_edge`, centred on the origin. */
[[nodiscard]] MassProperties SolidCube(double t_mass, double t_edge);

/**
 * @brief Why no real body can have these properties, or nothing when one can.
 *
 * A real body has a positive mass and positive principal moments, none of which exceeds the
 * sum of the other two.
 */
[[nodiscard]] std::optional<std::string> PhysicalDefect(const MassProperties& t_body);

}  // namespace hexapod::convert

#endif  // HEXAPOD_CONVERT_MASS_PROPERTIES_H_
