/**
 * @file mesh.cc
 * @brief A triangle mesh, and the solid it encloses.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_convert/mesh.h"

#include <Eigen/Geometry>
#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace hexapod::convert {

namespace {

// A tetrahedron between the origin and a triangle (a, b, c) has the signed volume det/6,
// where det = a·(b×c). Over it, the integral of x is det/24 (a+b+c) and the integral of
// x xᵀ is det/120 (aaᵀ + bbᵀ + ccᵀ + (a+b+c)(a+b+c)ᵀ). Summed over a closed surface the
// parts outside the solid cancel.
constexpr double kVolumeDivisor{6.0};
constexpr double kFirstMomentDivisor{24.0};
constexpr double kSecondMomentDivisor{120.0};

using GridKey = std::tuple<std::int64_t, std::int64_t, std::int64_t>;

GridKey CellOf(const Eigen::Vector3d& t_point, double t_tolerance) {
  return {std::llround(t_point.x() / t_tolerance), std::llround(t_point.y() / t_tolerance),
          std::llround(t_point.z() / t_tolerance)};
}

struct Moments {
  double six_volumes{0.0};
  Eigen::Vector3d first{Eigen::Vector3d::Zero()};
  Eigen::Matrix3d second{Eigen::Matrix3d::Zero()};
};

Moments MomentsOf(const TriangleMesh& t_mesh) {
  Moments sum;
  for (const auto& triangle : t_mesh.triangles) {
    const Eigen::Vector3d& first = t_mesh.points[triangle[0]];
    const Eigen::Vector3d& second = t_mesh.points[triangle[1]];
    const Eigen::Vector3d& third = t_mesh.points[triangle[2]];
    const double det = first.dot(second.cross(third));
    const Eigen::Vector3d total = first + second + third;
    sum.six_volumes += det;
    sum.first += det * total;
    sum.second += det * ((first * first.transpose()) + (second * second.transpose()) + (third * third.transpose()) +
                         (total * total.transpose()));
  }
  return sum;
}

}  // namespace

TriangleMesh Welded(const TriangleMesh& t_mesh, double t_tolerance) {
  if (!(t_tolerance > 0.0)) {
    throw std::invalid_argument("the weld tolerance must be positive");
  }
  TriangleMesh welded;
  std::map<GridKey, std::uint32_t> seen;
  std::vector<std::uint32_t> renamed;
  renamed.reserve(t_mesh.points.size());
  for (const Eigen::Vector3d& point : t_mesh.points) {
    const auto [place, added] =
        seen.try_emplace(CellOf(point, t_tolerance), static_cast<std::uint32_t>(welded.points.size()));
    if (added) {
      welded.points.push_back(point);
    }
    renamed.push_back(place->second);
  }
  for (const auto& triangle : t_mesh.triangles) {
    for (const std::uint32_t index : triangle) {
      if (index >= renamed.size()) {
        throw std::runtime_error(std::format("a triangle refers to point {} of {}", index, renamed.size()));
      }
    }
    const std::array<std::uint32_t, 3> moved{renamed[triangle[0]], renamed[triangle[1]], renamed[triangle[2]]};
    if (moved[0] != moved[1] && moved[1] != moved[2] && moved[2] != moved[0]) {
      welded.triangles.push_back(moved);
    }
  }
  return welded;
}

std::size_t UnmatchedEdges(const TriangleMesh& t_mesh) {
  // Walking a→b adds one to the edge {a, b}; walking b→a takes one away.
  std::map<std::pair<std::uint32_t, std::uint32_t>, int> balance;
  for (const auto& triangle : t_mesh.triangles) {
    for (std::size_t corner = 0; corner < triangle.size(); ++corner) {
      const std::uint32_t from = triangle.at(corner);
      const std::uint32_t next = triangle.at((corner + 1) % triangle.size());
      balance[std::minmax(from, next)] += from < next ? 1 : -1;
    }
  }
  return static_cast<std::size_t>(
      std::ranges::count_if(balance, [](const auto& t_edge) { return t_edge.second != 0; }));
}

double Volume(const TriangleMesh& t_mesh) { return MomentsOf(t_mesh).six_volumes / kVolumeDivisor; }

MassProperties SolidOf(const TriangleMesh& t_mesh, double t_density, std::size_t t_open_edges_allowed) {
  if (!(t_density > 0.0) || !std::isfinite(t_density)) {
    throw std::invalid_argument(std::format("density {} kg/m³ is not positive", t_density));
  }
  const TriangleMesh welded = Welded(t_mesh);
  if (const std::size_t open = UnmatchedEdges(welded); open > t_open_edges_allowed) {
    throw std::runtime_error(
        std::format("the surface is not closed: {} edges have no opposite, {} allowed", open, t_open_edges_allowed));
  }
  const Moments sum = MomentsOf(welded);
  const double volume = sum.six_volumes / kVolumeDivisor;
  if (!(volume > 0.0)) {
    throw std::runtime_error(std::format("the surface encloses {} m³: it is empty or inside out", volume));
  }
  const Eigen::Vector3d centre = sum.first / (kFirstMomentDivisor * volume);
  const Eigen::Matrix3d covariance = (sum.second / kSecondMomentDivisor) - (volume * centre * centre.transpose());
  return {.mass = t_density * volume,
          .centre = centre,
          .inertia = t_density * ((covariance.trace() * Eigen::Matrix3d::Identity()) - covariance)};
}

}  // namespace hexapod::convert
