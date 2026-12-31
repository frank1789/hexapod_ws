/**
 * @file gait_engine.cc
 * @brief The walking cycle.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/gait_engine.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <ranges>
#include <stdexcept>

namespace hexapod::gait {

namespace {

/** @brief The longest time one call may walk for, in seconds. */
constexpr double kLongestAdvance{0.1};

/** @brief At low speed steps become shorter rather than take longer than twice their time. */
constexpr double kSlowestShare{0.5};

/**
 * @brief From this share of a step on, the foot comes down where it was going.
 *
 * A new place this late would make it dart.
 */
constexpr double kCommitted{0.7};

/** @brief How far past the end of its step a foot may go before the base waits for it. */
constexpr double kSlack{1.02};

/** @brief A foot this close to its rest is there, in metres. */
constexpr double kAtRest{1e-8};

/** @brief Moments of the cycle this close are the same one. */
constexpr double kNow{1e-9};

/** @brief Stretches of time shorter than this are over, in seconds. */
constexpr double kInstant{1e-12};

/** @brief The part of a number after the point, for negative numbers too. */
double Wrap(const double t_value) { return t_value - std::floor(t_value); }

double Limit(const double t_value) { return std::isfinite(t_value) ? std::clamp(t_value, -1.0, 1.0) : 0.0; }

Drive WithinLimits(const Drive& t_drive) {
  return {.ahead = Limit(t_drive.ahead), .left = Limit(t_drive.left), .turn = Limit(t_drive.turn)};
}

/**
 * @brief Follow the smoothest curve that reaches `t_target` after `t_whole`
 * seconds, arriving at the constant speed `t_end`.
 *
 * It is the polynomial of degree five that fits position, speed and
 * acceleration at both ends.
 */
void Glide(double* t_position, double* t_speed, double* t_acceleration, const double t_target, const double t_end,
           const double t_whole, const double t_seconds) {
  // Over the whole curve, time runs from 0 to 1.
  const double speed = *t_speed * t_whole;
  const double bend = *t_acceleration * t_whole * t_whole / 2.0;
  const double way = t_target - *t_position - speed - bend;
  const double gain = (t_end * t_whole) - speed - (2.0 * bend);
  const double third = (10.0 * way) - (4.0 * gain) - bend;
  const double fourth = (-15.0 * way) + (7.0 * gain) + (2.0 * bend);
  const double fifth = (6.0 * way) - (3.0 * gain) - bend;
  const std::array<double, 6> curve{*t_position, speed, bend, third, fourth, fifth};

  // Horner's rule, which gives the first two derivatives on the way.
  const double share = t_seconds / t_whole;
  double value = 0.0;
  double slope = 0.0;
  double half_curvature = 0.0;
  for (const double coefficient : curve | std::views::reverse) {
    half_curvature = (half_curvature * share) + slope;
    slope = (slope * share) + value;
    value = (value * share) + coefficient;
  }
  const double curvature = 2.0 * half_curvature;
  *t_position = value;
  *t_speed = slope / t_whole;
  *t_acceleration = curvature / (t_whole * t_whole);
}

}  // namespace

GaitEngine::GaitEngine(const WalkSettings& t_settings) : settings_{t_settings} {
  for (const double value : {settings_.step_length, settings_.step_height, settings_.swing_time}) {
    if (!std::isfinite(value) || value <= 0.0) {
      throw std::invalid_argument("step length, step height and swing time must be above zero");
    }
  }
  if (!settings_.limits.AreUsable()) {
    throw std::invalid_argument("the limits of a step must rise from above zero to at most 0.2 m long and 0.1 m high");
  }
  if (!settings_.limits.length.Holds(settings_.step_length) || !settings_.limits.height.Holds(settings_.step_height)) {
    throw std::invalid_argument("the step to begin with is outside its own limits");
  }
  for (const Vector2& rest : settings_.rests) {
    const double distance = std::hypot(rest.x, rest.y);
    if (!std::isfinite(distance) || distance <= 0.0) {
      throw std::invalid_argument("every foot needs a resting place away from the centre of the base");
    }
    widest_ = std::max(widest_, distance);
  }
}

void GaitEngine::Select(const std::size_t t_gait) {
  if (t_gait >= kGaits.size()) {
    throw std::out_of_range("there is no such gait");
  }
  selected_ = t_gait;
}

void GaitEngine::SetPace(const double t_pace) {
  if (!std::isfinite(t_pace) || t_pace < kMinPace || t_pace > kMaxPace) {
    throw std::invalid_argument("the pace is outside what the walk accepts");
  }
  pace_ = t_pace;
}

void GaitEngine::SetStepLength(const double t_length) {
  if (!settings_.limits.length.Holds(t_length)) {
    throw std::invalid_argument("the step length is outside what the walk accepts");
  }
  settings_.step_length = t_length;
}

void GaitEngine::SetStepHeight(const double t_height) {
  if (!settings_.limits.height.Holds(t_height)) {
    throw std::invalid_argument("the step height is outside what the walk accepts");
  }
  settings_.step_height = t_height;
}

FootOffset GaitEngine::FootInBase(const std::size_t t_leg) const {
  const Vector2& rest = settings_.rests.at(t_leg);
  const FootOffset& foot = feet_.at(t_leg);
  return {.x = rest.x + foot.x, .y = rest.y + foot.y, .z = foot.z};
}

FootPlaces GaitEngine::FeetInBase() const {
  FootPlaces places;
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    places.at(leg) = FootInBase(leg);
  }
  return places;
}

bool GaitEngine::AnyInTheAir() const noexcept {
  return std::ranges::any_of(steps_, [](const auto& t_step) { return t_step.has_value(); });
}

bool GaitEngine::AtRest(const std::size_t t_leg) const {
  const FootOffset& foot = feet_.at(t_leg);
  return std::hypot(foot.x, foot.y, foot.z) < kAtRest;
}

bool GaitEngine::moving() const noexcept { return !IsNothing(drive_); }

double GaitEngine::Passed(const double t_seconds) const {
  // So the way of a foot does not depend on the pace, not even on a change under a foot in the air.
  return pace_ * (std::isfinite(t_seconds) ? std::clamp(t_seconds, 0.0, kLongestAdvance) : 0.0);
}

void GaitEngine::Approach(const Drive& t_wanted, const double t_passed) {
  const Drive wanted = Changing() ? Drive{} : WithinLimits(t_wanted);
  // From standing to full speed in the time of a step.
  const double most = t_passed / settings_.swing_time;
  const double ahead = wanted.ahead - drive_.ahead;
  const double left = wanted.left - drive_.left;
  const double turn = wanted.turn - drive_.turn;
  const double way = std::hypot(ahead, left, turn);
  if (way <= most) {
    drive_ = wanted;
    return;
  }
  const double share = most / way;
  drive_.ahead += ahead * share;
  drive_.left += left * share;
  drive_.turn += turn * share;
}

GaitEngine::Flow GaitEngine::FlowFor(const Gait& t_gait) const {
  Flow flow;
  flow.quickest = t_gait.swing / settings_.swing_time;
  // At full speed the base goes over one step while a foot stands.
  const double top = base_length_ * flow.quickest / (1.0 - t_gait.swing);
  flow.twist = {.ahead = drive_.ahead * top, .left = drive_.left * top, .turn = drive_.turn * top / widest_};

  const auto under = [&flow](const Vector2& t_rest) {
    return Vector2{.x = (flow.twist.turn * t_rest.y) - flow.twist.ahead,
                   .y = -(flow.twist.turn * t_rest.x) - flow.twist.left};
  };
  double fastest = 0.0;
  for (const Vector2& rest : settings_.rests) {
    const Vector2 speed = under(rest);
    fastest = std::max(fastest, std::hypot(speed.x, speed.y));
  }
  if (fastest > top) {  // directions together: no foot goes faster than with one alone
    const double share = top / fastest;
    flow.twist = {.ahead = flow.twist.ahead * share, .left = flow.twist.left * share, .turn = flow.twist.turn * share};
    fastest = top;
  }
  std::ranges::transform(settings_.rests, flow.ground.begin(), under);

  flow.usual = flow.quickest * std::max(fastest / top, kSlowestShare);
  // Half a stride ahead, so that the foot passes its rest half way through.
  const double half_standing = (1.0 - t_gait.swing) / flow.usual / 2.0;
  flow.ahead = half_standing;
  return flow;
}

double GaitEngine::StandingTime(const std::size_t t_leg, const Flow& t_flow) const {
  const FootOffset& foot = feet_.at(t_leg);
  const Vector2& speed = t_flow.ground.at(t_leg);
  const double radius = strides_.at(t_leg).longest / 2.0 * kSlack;
  const double square = (speed.x * speed.x) + (speed.y * speed.y);
  if (square == 0.0) {
    return std::numeric_limits<double>::infinity();
  }
  const double along = (foot.x * speed.x) + (foot.y * speed.y);
  const double root = (along * along) - (square * ((foot.x * foot.x) + (foot.y * foot.y) - (radius * radius)));
  return root > 0.0 ? std::max(0.0, (std::sqrt(root) - along) / square) : 0.0;
}

double GaitEngine::BestPhase(const Gait& t_gait, const Flow& t_flow) const {
  // The moment at which feet that stand like this can go on for longest.
  double best = 0.0;
  double most = -1.0;
  for (const double phase : t_gait.lifts) {
    double spare = std::numeric_limits<double>::infinity();
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      const double since = Wrap(phase - t_gait.lifts.at(leg));
      if (since > kNow) {  // the others lift now
        spare = std::min(spare, StandingTime(leg, t_flow) / (1.0 - since));
      }
    }
    if (spare > most || (spare == most && phase < best)) {
      best = phase;
      most = spare;
    }
  }
  return best;
}

double GaitEngine::PhaseToSettle(const Gait& t_gait, const double t_otherwise) const {
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    if (!AtRest(leg)) {
      return t_gait.lifts.at(leg);
    }
  }
  return t_otherwise;
}

void GaitEngine::LiftFeet(const std::array<double, kLegCount>& t_since, const Flow& t_flow) {
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    if (t_since.at(leg) >= kNow || steps_.at(leg) || (!moving() && AtRest(leg))) {
      continue;
    }
    const Vector2& ground = t_flow.ground.at(leg);
    strides_.at(leg) = {.lifted_with = settings_.step_length, .longest = settings_.step_length};
    steps_.at(leg) = Step{.x = {.speed = ground.x},
                          .y = {.speed = ground.y},
                          .lifted_from = feet_.at(leg).z,
                          .height = settings_.step_height,
                          .target = std::nullopt};
  }
}

double GaitEngine::NeededRate(const std::array<double, kLegCount>& t_since, const Flow& t_flow) const {
  double needed = 0.0;
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    if (!steps_.at(leg)) {
      needed = std::max(needed, (1.0 - t_since.at(leg)) / std::max(StandingTime(leg, t_flow), kNow));
    }
  }
  return needed;
}

double GaitEngine::LengthToGoBy(const std::array<double, kLegCount>& t_since, const Flow& t_flow) const {
  double length = settings_.step_length;
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    const auto& [lifted_with, longest] = strides_.at(leg);
    if (lifted_with >= longest) {
      continue;  // it can stand under every length there was since
    }
    // Landed short, it has half of its own step and half of the longest one to go. Known already while it is in
    // the air, so that the base need not slow down when it lands.
    const double bearable = steps_.at(leg)
                                ? (lifted_with + longest) / 2.0
                                : base_length_ * StandingTime(leg, t_flow) * t_flow.quickest / (1.0 - t_since.at(leg));
    length = std::min(length, bearable);
  }
  // The limit keeps a division by zero away. A standing foot with no reach left, after a new gait or another way, can
  // bear nothing: the length of the base would come down to 0, and the speeds and the landing places are divided by it.
  // The base waits for such a foot all the same, by the rate it needs.
  return std::max(length, settings_.limits.length.least);
}

void GaitEngine::MoveFoot(const std::size_t t_leg, const Pose2& t_moved) {
  const Vector2& rest = settings_.rests.at(t_leg);
  FootOffset& foot = feet_.at(t_leg);
  const Vector2 seen = SeenAfter(t_moved, {.x = rest.x + foot.x, .y = rest.y + foot.y});
  foot.x = seen.x - rest.x;
  foot.y = seen.y - rest.y;
}

void GaitEngine::SwingFoot(const std::size_t t_leg, const Flow& t_flow, const double t_swing, const double t_since,
                           const double t_rate, const double t_slowed, const double t_seconds) {
  std::optional<Step>& in_the_air = steps_.at(t_leg);
  if (!in_the_air) {
    return;
  }
  Step& step = *in_the_air;
  FootOffset& foot = feet_.at(t_leg);
  const Vector2& ground = t_flow.ground.at(t_leg);
  if (!step.target || t_since < kCommitted * t_swing) {
    // The ground runs as fast as the length of the base says, but this foot keeps to its own.
    const double ahead = t_flow.ahead * (strides_.at(t_leg).lifted_with / base_length_);
    step.target = Vector2{.x = -ground.x * ahead, .y = -ground.y * ahead};
  }
  const Vector2 target = *step.target;

  const double whole = (t_swing - t_since) / t_rate;
  if (whole - t_seconds < kNow) {
    foot = {.x = target.x, .y = target.y, .z = 0.0};
    in_the_air.reset();
    return;
  }
  Glide(&foot.x, &step.x.speed, &step.x.acceleration, target.x, ground.x * t_slowed, whole, t_seconds);
  Glide(&foot.y, &step.y.speed, &step.y.acceleration, target.y, ground.y * t_slowed, whole, t_seconds);
  const double done = (t_since + (t_rate * t_seconds)) / t_swing;
  const double arch = std::sin(std::numbers::pi * done);
  const double settled = done * done * (3.0 - (2.0 * done));
  foot.z = (step.lifted_from * (1.0 - settled)) + (step.height * arch * arch);
}

double GaitEngine::AdvanceStretch(const double t_left) {
  if (Changing() && !AnyInTheAir()) {
    current_ = selected_;
    fresh_ = true;
  }
  for (Stride& stride : strides_) {
    stride.longest = std::max(stride.longest, settings_.step_length);
  }
  const Gait& gait = kGaits.at(current_);
  const Flow flow = FlowFor(gait);

  if (fresh_ || !(AnyInTheAir() || moving())) {
    phase_ = BestPhase(gait, flow);
    if (!moving()) {
      phase_ = PhaseToSettle(gait, phase_);
    }
    fresh_ = false;
  }

  std::array<double, kLegCount> since{};
  std::ranges::transform(gait.lifts, since.begin(), [this](const double t_lift) {
    const double moment = Wrap(phase_ - t_lift);
    return moment > 1.0 - kNow ? 0.0 : moment;
  });
  if (!Changing()) {
    LiftFeet(since, flow);
  }
  if (!moving() && !AnyInTheAir()) {  // every foot is down at rest
    walking_ = false;
    return t_left;
  }

  double rate = flow.quickest;
  double slowed = 1.0;
  if (moving()) {  // keep up with the feet on the ground, or make the base wait for them
    const double needed = NeededRate(since, flow);
    rate = std::min(std::max(needed, flow.usual), flow.quickest);
    slowed = needed > rate ? rate / needed : 1.0;
  }

  const double length = LengthToGoBy(since, flow);

  double seconds = t_left;
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    const double event = ((steps_.at(leg) ? gait.swing : 1.0) - since.at(leg)) / rate;
    if (event > 0.0) {
      seconds = std::min(seconds, event);
    }
  }

  const Pose2 moved =
      Travel({.ahead = flow.twist.ahead * slowed, .left = flow.twist.left * slowed, .turn = flow.twist.turn * slowed},
             seconds);
  base_ = Compose(base_, moved);
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    if (steps_.at(leg)) {
      SwingFoot(leg, flow, gait.swing, since.at(leg), rate, slowed, seconds);
    } else {
      MoveFoot(leg, moved);
    }
  }
  // From nothing to the longest step in the time a foot is in the air: so a base that has to be slower for a foot
  // that lifts now is so when the foot lands.
  const double most = settings_.limits.length.most * seconds / settings_.swing_time;
  base_length_ = std::clamp(length, base_length_ - most, base_length_ + most);
  phase_ = Wrap(phase_ + (rate * seconds));
  return seconds;
}

void GaitEngine::Advance(const Drive& t_wanted, const double t_seconds) {
  if (!walking_) {
    if (IsNothing(WithinLimits(t_wanted))) {
      return;
    }
    walking_ = true;
    current_ = selected_;
    fresh_ = true;
    drive_ = {};
    base_length_ = settings_.step_length;
    strides_.fill({.lifted_with = settings_.step_length, .longest = settings_.step_length});
  }
  double left = Passed(t_seconds);
  Approach(t_wanted, left);
  while (walking_ && left > kInstant) {
    left -= AdvanceStretch(left);
  }
}

void GaitEngine::Hold(const Drive& t_wanted, const double t_seconds) {
  if (walking_) {
    Approach(t_wanted, Passed(t_seconds));
  }
}

}  // namespace hexapod::gait
