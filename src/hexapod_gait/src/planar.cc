/**
 * @file planar.cc
 * @brief Places and movements on the ground.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/planar.h"

#include <cmath>

namespace hexapod::gait {

namespace {

/** @brief Below this turn, in radians, an arc is a straight line. */
constexpr double kStraight{1e-9};

}  // namespace

Pose2 Compose(const Pose2& t_place, const Pose2& t_moved) noexcept {
  const double cosine = std::cos(t_place.yaw);
  const double sine = std::sin(t_place.yaw);
  return {.x = t_place.x + (t_moved.x * cosine) - (t_moved.y * sine),
          .y = t_place.y + (t_moved.x * sine) + (t_moved.y * cosine),
          .yaw = t_place.yaw + t_moved.yaw};
}

Vector2 SeenAfter(const Pose2& t_moved, const Vector2& t_point) noexcept {
  const double cosine = std::cos(t_moved.yaw);
  const double sine = std::sin(t_moved.yaw);
  const double from_x = t_point.x - t_moved.x;
  const double from_y = t_point.y - t_moved.y;
  return {.x = (from_x * cosine) + (from_y * sine), .y = (from_y * cosine) - (from_x * sine)};
}

Pose2 Travel(const Twist2& t_twist, const double t_seconds) noexcept {
  const double yaw = t_twist.turn * t_seconds;
  if (std::abs(yaw) < kStraight) {
    return {.x = t_twist.ahead * t_seconds, .y = t_twist.left * t_seconds, .yaw = yaw};
  }
  const double along = std::sin(yaw) / t_twist.turn;
  const double across = (1.0 - std::cos(yaw)) / t_twist.turn;
  return {.x = (t_twist.ahead * along) - (t_twist.left * across),
          .y = (t_twist.ahead * across) + (t_twist.left * along),
          .yaw = yaw};
}

}  // namespace hexapod::gait
