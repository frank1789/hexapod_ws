/**
 * @file tilt_filter.cc
 * @brief From the pull of gravity to how the joypad is held.
 *
 * SPDX-License-Identifier: MIT
 */

#include "tilt_filter.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace hexapod::joypad {

namespace {

constexpr double kShortestFilter{0.01};
constexpr double kLongestFilter{2.0};
constexpr double kShortestStill{0.5};
constexpr double kLongestStill{30.0};

/** @brief In g. With less than this left there is no saying which way is down: the last tilt stays. */
constexpr double kLeastPull{0.2};

double Length(const Acceleration& t_vector) noexcept { return std::hypot(t_vector.x, t_vector.y, t_vector.z); }

bool IsSign(const int t_value) noexcept { return t_value == 1 || t_value == -1; }

}  // namespace

TiltFilter::TiltFilter(const TiltSettings& t_settings) : settings_{t_settings} {
  if (const bool usable = settings_.filter_s >= kShortestFilter && settings_.filter_s <= kLongestFilter; !usable) {
    throw std::invalid_argument("the filter of the tilt must be from 0.01 to 2 s");
  }
  if (const bool usable = settings_.still_s >= kShortestStill && settings_.still_s <= kLongestStill; !usable) {
    throw std::invalid_argument("the time without a change of the tilt must be from 0.5 to 30 s");
  }
  if (!IsSign(settings_.roll_sign) || !IsSign(settings_.pitch_sign)) {
    throw std::invalid_argument("a sign of the tilt must be 1 or -1");
  }
}

void TiltFilter::Update(const std::optional<Acceleration>& t_sample, const double t_seconds) noexcept {
  const double passed = std::isfinite(t_seconds) ? std::max(t_seconds, 0.0) : 0.0;
  const bool is_same =
      t_sample && last_ && t_sample->x == last_->x && t_sample->y == last_->y && t_sample->z == last_->z;
  same_for_s_ = is_same ? same_for_s_ + passed : 0.0;
  last_ = t_sample;
  if (!t_sample || same_for_s_ >= settings_.still_s) {
    gravity_.reset();
    tilt_.reset();
    return;
  }
  const double length = Length(*t_sample);
  // All zero is a device the joypad has not sent anything to yet.
  if (!std::isfinite(length) || length == 0.0) {
    return;
  }
  if (gravity_) {
    const double share = -std::expm1(-passed / settings_.filter_s);
    const auto towards = [share](const double t_from, const double t_to) { return t_from + (share * (t_to - t_from)); };
    *gravity_ = {.x = towards(gravity_->x, t_sample->x),
                 .y = towards(gravity_->y, t_sample->y),
                 .z = towards(gravity_->z, t_sample->z)};
  } else {
    gravity_ = t_sample;
  }
  const double pull = Length(*gravity_);
  if (pull < kLeastPull) {
    return;
  }
  // x points to the right: with the left side up it leans down. z points to the person, who is up when the far side
  // is down.
  tilt_ = Tilt{.roll = settings_.roll_sign * std::asin(std::clamp(-gravity_->x / pull, -1.0, 1.0)),
               .pitch = settings_.pitch_sign * std::asin(std::clamp(gravity_->z / pull, -1.0, 1.0))};
}

}  // namespace hexapod::joypad
