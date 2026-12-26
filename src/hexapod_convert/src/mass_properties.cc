/**
 * @file mass_properties.cc
 * @brief Mass, centre of mass and inertia of a rigid body, and how they add up.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_convert/mass_properties.h"

#include <Eigen/Eigenvalues>
#include <Eigen/Geometry>
#include <cmath>
#include <format>

namespace hexapod::convert {

namespace {

/** @brief How far the largest principal moment may exceed the sum of the other two. */
constexpr double kTriangleSlack{1e-9};

/** @brief The moments of a cube are its mass times its edge squared, over this. */
constexpr double kCubeDivisor{6.0};

/** @brief Inertia of a point mass about a point `t_offset` away from it. */
Eigen::Matrix3d PointInertia(double t_mass, const Eigen::Vector3d& t_offset) {
  return t_mass * ((t_offset.squaredNorm() * Eigen::Matrix3d::Identity()) - (t_offset * t_offset.transpose()));
}

}  // namespace

Eigen::Matrix3d RotationFromRpy(const Eigen::Vector3d& t_rpy) {
  return (Eigen::AngleAxisd{t_rpy.z(), Eigen::Vector3d::UnitZ()} *
          Eigen::AngleAxisd{t_rpy.y(), Eigen::Vector3d::UnitY()} *
          Eigen::AngleAxisd{t_rpy.x(), Eigen::Vector3d::UnitX()})
      .toRotationMatrix();
}

MassProperties Moved(const MassProperties& t_body, const Pose& t_pose) {
  return {.mass = t_body.mass,
          .centre = (t_pose.rotation * t_body.centre) + t_pose.translation,
          .inertia = t_pose.rotation * t_body.inertia * t_pose.rotation.transpose()};
}

MassProperties Scaled(const MassProperties& t_body, double t_factor) {
  return {.mass = t_body.mass * t_factor, .centre = t_body.centre, .inertia = t_body.inertia * t_factor};
}

MassProperties Combined(std::span<const MassProperties> t_bodies) {
  MassProperties whole;
  Eigen::Vector3d first_moment{Eigen::Vector3d::Zero()};
  for (const MassProperties& body : t_bodies) {
    whole.mass += body.mass;
    first_moment += body.mass * body.centre;
  }
  if (whole.mass <= 0.0) {
    return {};
  }
  whole.centre = first_moment / whole.mass;
  for (const MassProperties& body : t_bodies) {
    whole.inertia += body.inertia + PointInertia(body.mass, body.centre - whole.centre);
  }
  return whole;
}

MassProperties SolidCube(double t_mass, double t_edge) {
  return {.mass = t_mass,
          .centre = Eigen::Vector3d::Zero(),
          .inertia = (t_mass * t_edge * t_edge / kCubeDivisor) * Eigen::Matrix3d::Identity()};
}

std::optional<std::string> PhysicalDefect(const MassProperties& t_body) {
  if (!std::isfinite(t_body.mass) || t_body.mass <= 0.0) {
    return std::format("mass {} kg is not positive", t_body.mass);
  }
  if (!t_body.inertia.allFinite() || !t_body.centre.allFinite()) {
    return "a value is not finite";
  }
  if (!t_body.inertia.isApprox(t_body.inertia.transpose())) {
    return "the inertia tensor is not symmetric";
  }
  const Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> solver{t_body.inertia, Eigen::EigenvaluesOnly};
  const Eigen::Vector3d& moments = solver.eigenvalues();  // ascending
  if (moments.x() <= 0.0) {
    return std::format("principal moment {} kg·m² is not positive", moments.x());
  }
  if (moments.x() + moments.y() < moments.z() * (1.0 - kTriangleSlack)) {
    return std::format("principal moments {}, {}, {} kg·m² break the triangle inequality", moments.x(), moments.y(),
                       moments.z());
  }
  return std::nullopt;
}

}  // namespace hexapod::convert
