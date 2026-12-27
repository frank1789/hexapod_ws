/**
 * @file track.cc
 * @brief Where the walk says the base has been.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_dashboard/track.h"

#include <cmath>
#include <numbers>
#include <stdexcept>

namespace hexapod::dashboard {

namespace {

/** @brief A longer track is a message too large to send ten times a second. */
constexpr std::size_t kLongestTrack{10000};
/** @brief A track of one pose is a dot. */
constexpr std::size_t kShortestTrack{2};
constexpr double kWholeTurn{2.0 * std::numbers::pi};

double Distance(const BasePose& t_from, const BasePose& t_to) {
  return std::hypot(t_to.x - t_from.x, t_to.y - t_from.y);
}

/** @brief How far apart two headings are, the short way round: from 0 to π. */
double Turned(const BasePose& t_from, const BasePose& t_to) {
  return std::abs(std::remainder(t_to.yaw - t_from.yaw, kWholeTurn));
}

}  // namespace

YawRotation RotationOfYaw(const double t_yaw) {
  // A quaternion turns by twice the angle it is made from.
  const double half = t_yaw / 2.0;
  return {.z = std::sin(half), .w = std::cos(half)};
}

Track::Track(const TrackSettings& t_settings) : settings_{t_settings} {
  if (const bool usable = std::isfinite(t_settings.step_m) && t_settings.step_m > 0.0; !usable) {
    throw std::invalid_argument("the step of the track must be above zero");
  }
  if (const bool usable = t_settings.turn_rad > 0.0 && t_settings.turn_rad <= std::numbers::pi; !usable) {
    throw std::invalid_argument("the turn of the track must be above zero and at most half a turn");
  }
  if (const bool usable = std::isfinite(t_settings.jump_m) && t_settings.jump_m > t_settings.step_m; !usable) {
    throw std::invalid_argument("the jump of the track must be above its step");
  }
  if (const bool usable = t_settings.length >= kShortestTrack && t_settings.length <= kLongestTrack; !usable) {
    throw std::invalid_argument("the track keeps from 2 to 10000 poses");
  }
}

void Track::Add(const BasePose& t_pose) {
  if (const bool usable = std::isfinite(t_pose.x) && std::isfinite(t_pose.y) && std::isfinite(t_pose.yaw); !usable) {
    throw std::invalid_argument("the pose of the base is not made of numbers");
  }
  if (newest_ && Distance(*newest_, t_pose) > settings_.jump_m) {
    poses_.clear();
  }
  newest_ = t_pose;
  const bool moved = poses_.empty() || Distance(poses_.back(), t_pose) > settings_.step_m ||
                     Turned(poses_.back(), t_pose) > settings_.turn_rad;
  if (!moved) {
    return;
  }
  poses_.push_back(t_pose);
  if (poses_.size() > settings_.length) {
    poses_.pop_front();
  }
}

}  // namespace hexapod::dashboard
