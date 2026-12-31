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
  return t_one.ahead == t_other.ahead && t_one.left == t_other.left && t_one.up == t_other.up &&
         t_one.roll == t_other.roll && t_one.pitch == t_other.pitch && t_one.yaw == t_other.yaw;
}

/** @brief How long a call lasts, times the pace. */
double Passed(const double t_pace, const double t_seconds) {
  return t_pace * (std::isfinite(t_seconds) ? std::clamp(t_seconds, 0.0, kLongestAdvance) : 0.0);
}

/** @brief The same move, ending at the rest wherever it would go on to the other side. */
BodyMove UpToTheRest(const BodyMove& t_from, const BodyMove& t_to) noexcept {
  const auto end = [](const double t_was, const double t_is) { return t_was * t_is < 0.0 ? 0.0 : t_is; };
  return {.ahead = end(t_from.ahead, t_to.ahead),
          .left = end(t_from.left, t_to.left),
          .up = end(t_from.up, t_to.up),
          .roll = end(t_from.roll, t_to.roll),
          .pitch = end(t_from.pitch, t_to.pitch),
          .yaw = end(t_from.yaw, t_to.yaw)};
}

/** @brief Whether nothing goes further from the rest, for a move @ref UpToTheRest. */
bool LeadsToTheRest(const BodyMove& t_from, const BodyMove& t_to) noexcept {
  const auto closer = [](const double t_was, const double t_is) { return std::abs(t_is) <= std::abs(t_was); };
  return closer(t_from.ahead, t_to.ahead) && closer(t_from.left, t_to.left) && closer(t_from.up, t_to.up) &&
         closer(t_from.roll, t_to.roll) && closer(t_from.pitch, t_to.pitch) && closer(t_from.yaw, t_to.yaw);
}

/** @brief The parts the way to the rest is searched in for a place within reach. */
constexpr int kParts{64};

BodyMove Share(const BodyMove& t_move, const double t_share) noexcept {
  return {.ahead = t_move.ahead * t_share,
          .left = t_move.left * t_share,
          .up = t_move.up * t_share,
          .roll = t_move.roll * t_share,
          .pitch = t_move.pitch * t_share,
          .yaw = t_move.yaw * t_share};
}

}  // namespace

BodyMoves::BodyMoves(const BodySettings& t_settings, LegOut t_leg_out)
    : settings_{t_settings}, leg_out_{std::move(t_leg_out)} {
  if (!IsSpeed(settings_.shift_rate) || !IsSpeed(settings_.up_rate) || !IsSpeed(settings_.yaw_rate) ||
      !IsSpeed(settings_.tilt_rate)) {
    throw std::invalid_argument("the speeds of the body must be above zero");
  }
  if (!HoldsTheRest(Around(settings_.shift_most)) || !HoldsTheRest(settings_.up) ||
      !HoldsTheRest(Around(settings_.yaw_most)) || !HoldsTheRest(Around(settings_.tilt_most))) {
    throw std::invalid_argument("the limits of the body must have its rest between them");
  }
  if (!leg_out_) {
    throw std::invalid_argument("the body needs to know what its legs reach");
  }
}

void BodyMoves::Take(const BodyMove& t_next, const FootPlaces& t_feet) {
  held_by_.reset();
  if (AreSame(t_next, move_)) {
    return;
  }
  const auto leg = leg_out_(t_next, t_feet);
  if (!leg) {
    move_ = t_next;
    return;
  }
  const BodyMove back = UpToTheRest(move_, t_next);
  if (!LeadsToTheRest(move_, back)) {
    held_by_ = leg;
    return;
  }
  int part = kParts;
  while (part > 0 && leg_out_(Share(back, static_cast<double>(part) / kParts), t_feet)) {
    --part;
  }
  move_ = Share(back, static_cast<double>(part) / kParts);
}

void BodyMoves::Advance(const BodyDrive& t_wanted, const double t_pace, const double t_seconds,
                        const FootPlaces& t_feet) {
  if (t_wanted.recentre) {
    before_lean_.reset();
    Take({}, t_feet);
    return;
  }
  const double passed = Passed(t_pace, t_seconds);
  if (t_wanted.lean && !before_lean_) {
    before_lean_ = {.roll = move_.roll, .pitch = move_.pitch};
  } else if (!t_wanted.lean && (t_wanted.roll != 0.0 || t_wanted.pitch != 0.0)) {
    before_lean_.reset();
  }
  // Following a tilt or on the way back from one, the controls of the tilt have no part in it.
  const bool is_leaning = before_lean_.has_value();
  const auto along = [passed](const double t_from, const double t_drive, const double t_rate, const Range& t_range) {
    return std::clamp(t_from + (std::clamp(t_drive, -1.0, 1.0) * t_rate * passed), t_range.least, t_range.most);
  };
  const Range shift = Around(settings_.shift_most);
  const Range tilt = Around(settings_.tilt_most);
  Take({.ahead = along(move_.ahead, t_wanted.ahead, settings_.shift_rate, shift),
        .left = along(move_.left, t_wanted.left, settings_.shift_rate, shift),
        .up = along(move_.up, t_wanted.up, settings_.up_rate, settings_.up),
        .roll = along(move_.roll, is_leaning ? 0.0 : t_wanted.roll, settings_.tilt_rate, tilt),
        .pitch = along(move_.pitch, is_leaning ? 0.0 : t_wanted.pitch, settings_.tilt_rate, tilt),
        .yaw = along(move_.yaw, t_wanted.yaw, settings_.yaw_rate, Around(settings_.yaw_most))},
       t_feet);
  if (!is_leaning) {
    return;
  }
  const Tilt goal = t_wanted.lean.value_or(*before_lean_);
  const auto held_by = held_by_;
  LeanTo({.roll = std::clamp(goal.roll, tilt.least, tilt.most), .pitch = std::clamp(goal.pitch, tilt.least, tilt.most)},
         settings_.tilt_rate * passed, t_feet);
  if (held_by) {
    held_by_ = held_by;
  }
  if (!t_wanted.lean && move_.roll == before_lean_->roll && move_.pitch == before_lean_->pitch) {
    before_lean_.reset();
  }
}

void BodyMoves::LeanTo(const Tilt& t_goal, const double t_most, const FootPlaces& t_feet) {
  const auto towards = [t_most](const double t_from, const double t_to) {
    return std::abs(t_to - t_from) <= t_most ? t_to : t_from + std::copysign(t_most, t_to - t_from);
  };
  const BodyMove from = move_;
  BodyMove both = from;
  both.roll = towards(from.roll, t_goal.roll);
  both.pitch = towards(from.pitch, t_goal.pitch);
  Take(both, t_feet);
  const auto leg = held_by_;
  if (!leg) {
    return;
  }
  BodyMove rolled = from;
  rolled.roll = both.roll;
  Take(rolled, t_feet);
  if (AreSame(move_, from)) {
    BodyMove pitched = from;
    pitched.pitch = both.pitch;
    Take(pitched, t_feet);
  }
  held_by_ = leg;
}

void BodyMoves::Yield(const double t_pace, const double t_seconds, const FootPlaces& t_feet) {
  const auto back = [passed = Passed(t_pace, t_seconds)](const double t_from, const double t_rate) {
    return t_from - std::clamp(t_from, -t_rate * passed, t_rate * passed);
  };
  Take({.ahead = back(move_.ahead, settings_.shift_rate),
        .left = back(move_.left, settings_.shift_rate),
        .up = back(move_.up, settings_.up_rate),
        .roll = back(move_.roll, settings_.tilt_rate),
        .pitch = back(move_.pitch, settings_.tilt_rate),
        .yaw = back(move_.yaw, settings_.yaw_rate)},
       t_feet);
}

}  // namespace hexapod::gait
