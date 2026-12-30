/**
 * @file joypad_drive.cc
 * @brief What the joypad asks of the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/joypad_drive.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace hexapod::gait {

namespace {

constexpr double kSteepestCurve{5.0};

}  // namespace

JoypadDrive::JoypadDrive(const double t_dead_zone, const double t_curve) : dead_zone_{t_dead_zone}, curve_{t_curve} {
  if (const bool usable = t_dead_zone >= 0.0 && t_dead_zone < 1.0; !usable) {
    throw std::invalid_argument("the dead zone must be at least 0 and below 1");
  }
  if (const bool usable = t_curve >= 1.0 && t_curve <= kSteepestCurve; !usable) {
    throw std::invalid_argument("the stick curve must be from 1 to 5");
  }
}

Drive JoypadDrive::Read(const WalkControls& t_controls) const noexcept {
  Drive drive;
  const double lean = std::hypot(t_controls.left_x, t_controls.left_y);
  if (std::isfinite(lean) && lean > dead_zone_) {
    const double strength = std::pow(std::min(1.0, (lean - dead_zone_) / (1.0 - dead_zone_)), curve_);
    drive.ahead = t_controls.left_y * strength / lean;
    drive.turn = -t_controls.left_x * strength / lean;  // to the right is a negative turn
  }
  drive.left = (t_controls.square ? 1.0 : 0.0) - (t_controls.circle ? 1.0 : 0.0);
  return drive;
}

Drive RestReturn::Apply(const Drive& t_wanted, const bool t_heard, const bool t_walking) noexcept {
  const bool released = t_heard && t_wanted.ahead == 0.0 && t_wanted.left == 0.0 && t_wanted.turn == 0.0;
  if (released && !t_walking) {
    returning_ = false;
  }
  return returning_ ? Drive{} : t_wanted;
}

}  // namespace hexapod::gait
