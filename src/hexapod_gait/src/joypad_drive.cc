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

/** @brief How far a trigger is pressed, 0 for one that says no number. */
double Pressed(const double t_trigger) noexcept {
  return std::isfinite(t_trigger) ? std::clamp(t_trigger, 0.0, 1.0) : 0.0;
}

/** @brief Two buttons that pull against each other. */
double Between(const bool t_more, const bool t_less) noexcept { return (t_more ? 1.0 : 0.0) - (t_less ? 1.0 : 0.0); }

}  // namespace

JoypadDrive::JoypadDrive(const double t_dead_zone, const double t_curve) : dead_zone_{t_dead_zone}, curve_{t_curve} {
  if (const bool usable = t_dead_zone >= 0.0 && t_dead_zone < 1.0; !usable) {
    throw std::invalid_argument("the dead zone must be at least 0 and below 1");
  }
  if (const bool usable = t_curve >= 1.0 && t_curve <= kSteepestCurve; !usable) {
    throw std::invalid_argument("the stick curve must be from 1 to 5");
  }
}

Vector2 JoypadDrive::Shape(const double t_x, const double t_y) const noexcept {
  const double lean = std::hypot(t_x, t_y);
  if (!std::isfinite(lean) || lean <= dead_zone_) {
    return {};
  }
  const double strength = std::pow(std::min(1.0, (lean - dead_zone_) / (1.0 - dead_zone_)), curve_);
  return {.x = t_x * strength / lean, .y = t_y * strength / lean};
}

BodyDrive JoypadDrive::ReadBody(const BodyControls& t_controls) const noexcept {
  const Vector2 stick = Shape(t_controls.right_x, t_controls.right_y);
  return {.ahead = Between(t_controls.arrow_up, t_controls.arrow_down),
          .left = Between(t_controls.arrow_left, t_controls.arrow_right),  // -translateZ of the rig
          .up = Pressed(t_controls.r2) - Pressed(t_controls.l2),
          .roll = -stick.x,   // -rotateX of the rig
          .pitch = -stick.y,  // +rotateZ of the rig, which turns about the right side and not the left
          .yaw = Between(t_controls.l1, t_controls.r1),
          .recentre = t_controls.triangle};
}

Drive JoypadDrive::Read(const WalkControls& t_controls) const noexcept {
  Drive drive;
  const Vector2 stick = Shape(t_controls.left_x, t_controls.left_y);
  drive.ahead = stick.y;
  drive.turn = -stick.x;  // to the right is a negative turn
  drive.left = Between(t_controls.square, t_controls.circle);
  return drive;
}

Drive RestReturn::Apply(const Drive& t_wanted, const bool t_heard, const bool t_walking) noexcept {
  const bool released = t_heard && IsNothing(t_wanted);
  if (released && !t_walking) {
    returning_ = false;
  }
  return returning_ ? Drive{} : t_wanted;
}

}  // namespace hexapod::gait
