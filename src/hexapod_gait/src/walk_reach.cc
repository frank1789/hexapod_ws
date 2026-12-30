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

WalkReach::WalkReach(const std::array<Vector2, kLegCount>& t_rests, const StepLimits& t_limits,
                     model::WalkPoseSolver t_solver)
    : solver_{std::move(t_solver)} {
  static_assert(kLegCount == model::kLegCount);
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    rests_.at(leg) = {t_rests.at(leg).x, t_rests.at(leg).y, 0.0};
  }
  const double half = t_limits.length.most / 2.0;
  const double high = t_limits.height.most;
  const auto around = [this](const double t_radius, const double t_height) {
    for (int direction = 0; direction < kDirections; ++direction) {
      const double angle = 2.0 * std::numbers::pi * direction / kDirections;
      model::FootArray feet = rests_;
      for (auto& foot : feet) {
        foot += Eigen::Vector3d{t_radius * std::cos(angle), t_radius * std::sin(angle), t_height};
      }
      steps_.push_back(feet);
    }
  };
  // The furthest places are at the rim: a leg that reaches the rim reaches what is inside it.
  around(kOnTheGround * half, 0.0);
  for (const double share : {0.1, 0.5, 1.0}) {
    around(kInTheAir * half, share * high);
  }
}

bool WalkReach::operator()(const BodyMove& t_move, const bool t_walking) const {
  const auto reaches =
      [this, move = model::BodyMove{.up = t_move.up, .roll = t_move.roll, .pitch = t_move.pitch, .yaw = t_move.yaw}](
          const model::FootArray& t_feet) { return solver_.Solve(t_feet, move).radians.has_value(); };
  return reaches(rests_) && (!t_walking || std::ranges::all_of(steps_, reaches));
}

}  // namespace hexapod::gait
