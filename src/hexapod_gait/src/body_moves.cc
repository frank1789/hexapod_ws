/**
 * @file body_moves.cc
 * @brief Moves the body over the feet, as the joypad says.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/body_moves.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace hexapod::gait {

namespace {

/** @brief The longest step of time that counts, as in the panel. */
constexpr double kLongestAdvance{0.1};

bool IsSpeed(const double t_rate) noexcept { return std::isfinite(t_rate) && t_rate > 0.0; }

/** @brief Whether the rest, 0, lies in a range with ends that are numbers. */
bool HoldsTheRest(const Range& t_range) noexcept {
  return std::isfinite(t_range.least) && std::isfinite(t_range.most) && t_range.Holds(0.0);
}

/** @brief The same way on both sides of the rest. */
constexpr Range Around(const double t_most) noexcept { return {.least = -t_most, .most = t_most}; }

bool AreSame(const BodyMove& t_one, const BodyMove& t_other) noexcept {
  return t_one.up == t_other.up && t_one.roll == t_other.roll && t_one.pitch == t_other.pitch &&
         t_one.yaw == t_other.yaw;
}

}  // namespace

BodyMoves::BodyMoves(const BodySettings& t_settings, Reaches t_reaches, const StepSize& t_largest)
    : settings_{t_settings}, reaches_{std::move(t_reaches)} {
  if (!IsSpeed(settings_.up_rate) || !IsSpeed(settings_.yaw_rate) || !IsSpeed(settings_.tilt_rate)) {
    throw std::invalid_argument("the speeds of the body must be above zero");
  }
  if (!HoldsTheRest(settings_.up) || !HoldsTheRest(Around(settings_.yaw_most)) ||
      !HoldsTheRest(Around(settings_.tilt_most))) {
    throw std::invalid_argument("the limits of the body must have its rest between them");
  }
  if (!reaches_ || !reaches_({}, t_largest)) {
    throw std::invalid_argument("the legs do not reach the longest and highest step with the body at rest");
  }
}

void BodyMoves::Advance(const BodyDrive& t_wanted, const double t_pace, const double t_seconds,
                        const std::optional<StepSize>& t_step) {
  held_ = false;
  const double seconds = std::isfinite(t_seconds) ? std::clamp(t_seconds, 0.0, kLongestAdvance) : 0.0;
  const auto along = [step = t_pace * seconds](const double t_from, const double t_drive, const double t_rate,
                                               const Range& t_range) {
    return std::clamp(t_from + (std::clamp(t_drive, -1.0, 1.0) * t_rate * step), t_range.least, t_range.most);
  };
  const Range tilt = Around(settings_.tilt_most);
  const BodyMove next =
      t_wanted.recentre
          ? BodyMove{}
          : BodyMove{.up = along(move_.up, t_wanted.up, settings_.up_rate, settings_.up),
                     .roll = along(move_.roll, t_wanted.roll, settings_.tilt_rate, tilt),
                     .pitch = along(move_.pitch, t_wanted.pitch, settings_.tilt_rate, tilt),
                     .yaw = along(move_.yaw, t_wanted.yaw, settings_.yaw_rate, Around(settings_.yaw_most))};
  if (AreSame(next, move_)) {
    return;
  }
  held_ = !reaches_(next, t_step);
  if (!held_) {
    move_ = next;
  }
}

}  // namespace hexapod::gait
