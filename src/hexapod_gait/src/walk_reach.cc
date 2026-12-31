/**
 * @file walk_reach.cc
 * @brief Whether the legs reach their feet with the body somewhere else.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/walk_reach.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <utility>

namespace hexapod::gait {

namespace {

/** @brief Directions around the rest: the places between two of them are 0.5 % closer to it. */
constexpr int kDirections{32};

}  // namespace

WalkReach::WalkReach(const std::array<Vector2, kLegCount>& t_rests, const StepSize& t_largest,
                     model::WalkPoseSolver t_solver)
    : solver_{std::move(t_solver)} {
  FootPlaces rests;
  std::ranges::transform(t_rests, rests.begin(),
                         [](const Vector2& t_rest) { return FootOffset{.x = t_rest.x, .y = t_rest.y, .z = 0.0}; });
  // Only the rim is asked about. A place can be too near for a joint as well as too far for the leg, and the rim
  // goes all around the rest: it has both the nearest place to the hip and the furthest one. That what lies
  // between two places within reach is within reach too is no law, but the walks of the tests go through it.
  const double half = t_largest.length / 2.0;
  const bool reaches = HasAround(rests, 0.0, 0.0) && HasAround(rests, kOnTheGround * half, 0.0) &&
                       std::ranges::all_of(kHeights, [&](const double t_share) {
                         return HasAround(rests, kInTheAir * half, t_share * t_largest.height);
                       });
  if (!reaches) {
    throw std::invalid_argument("the legs do not reach the longest and highest step with the body at rest");
  }
}

std::optional<std::size_t> WalkReach::operator()(const BodyMove& t_move, const FootPlaces& t_feet) const {
  static_assert(kLegCount == model::kLegCount);
  model::FootArray feet;
  std::ranges::transform(t_feet, feet.begin(),
                         [](const FootOffset& t_foot) { return Eigen::Vector3d{t_foot.x, t_foot.y, t_foot.z}; });
  const model::WalkPose pose = solver_.Solve(feet, {.ahead = t_move.ahead,
                                                    .left = t_move.left,
                                                    .up = t_move.up,
                                                    .roll = t_move.roll,
                                                    .pitch = t_move.pitch,
                                                    .yaw = t_move.yaw});
  if (pose.radians) {
    return std::nullopt;
  }
  if (!pose.leg) {
    throw std::invalid_argument(pose.problem);
  }
  return pose.leg;
}

bool WalkReach::HasAround(const FootPlaces& t_rests, const double t_radius, const double t_height) const {
  for (int direction = 0; direction < kDirections; ++direction) {
    const double angle = 2.0 * std::numbers::pi * direction / kDirections;
    FootPlaces feet = t_rests;
    for (auto& foot : feet) {
      foot = {.x = foot.x + (t_radius * std::cos(angle)), .y = foot.y + (t_radius * std::sin(angle)), .z = t_height};
    }
    if ((*this)({}, feet)) {
      return false;
    }
  }
  return true;
}

}  // namespace hexapod::gait
