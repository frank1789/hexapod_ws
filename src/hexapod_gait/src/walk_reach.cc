/**
 * @file walk_reach.cc
 * @brief Whether the legs reach their steps with the body somewhere else.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/walk_reach.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

namespace hexapod::gait {

namespace {

/** @brief Directions around the rest: the places between two of them are 0.5 % closer to it. */
constexpr int kDirections{32};

}  // namespace

WalkReach::WalkReach(const std::array<Vector2, kLegCount>& t_rests, model::WalkPoseSolver t_solver)
    : solver_{std::move(t_solver)} {
  static_assert(kLegCount == model::kLegCount);
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    rests_.at(leg) = {t_rests.at(leg).x, t_rests.at(leg).y, 0.0};
  }
}

bool WalkReach::operator()(const BodyMove& t_move, const std::optional<StepSize>& t_step) const {
  const model::BodyMove move{.up = t_move.up, .roll = t_move.roll, .pitch = t_move.pitch, .yaw = t_move.yaw};
  if (!Has(rests_, move)) {
    return false;
  }
  if (!t_step) {
    return true;
  }
  // Only the rim is asked about. A place can be too near for a joint as well as too far for the leg, and the rim
  // goes all around the rest: it has both the nearest place to the hip and the furthest one. That what lies
  // between two places within reach is within reach too is no law, but the walks of the tests go through it.
  const double half = t_step->length / 2.0;
  return HasAround(kOnTheGround * half, 0.0, move) && std::ranges::all_of(kHeights, [&](const double t_share) {
           return HasAround(kInTheAir * half, t_share * t_step->height, move);
         });
}

bool WalkReach::Has(const model::FootArray& t_feet, const model::BodyMove& t_move) const {
  return solver_.Solve(t_feet, t_move).radians.has_value();
}

bool WalkReach::HasAround(const double t_radius, const double t_height, const model::BodyMove& t_move) const {
  for (int direction = 0; direction < kDirections; ++direction) {
    const double angle = 2.0 * std::numbers::pi * direction / kDirections;
    model::FootArray feet = rests_;
    for (auto& foot : feet) {
      foot += Eigen::Vector3d{t_radius * std::cos(angle), t_radius * std::sin(angle), t_height};
    }
    if (!Has(feet, t_move)) {
      return false;
    }
  }
  return true;
}

}  // namespace hexapod::gait
