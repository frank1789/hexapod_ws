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
  strides_.fill(settings_.step_length);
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
  if (!walking_) {
    settings_.step_length = t_length;
    strides_.fill(t_length);
  } else if (asked_length_ || t_length != settings_.step_length) {
    // Also when it is the old one again: the lifts left out since are made up for by a fresh start.
    asked_length_ = t_length;
  }
}

void GaitEngine::SetStepHeight(const double t_height) {
  if (!settings_.limits.height.Holds(t_height)) {
    throw std::invalid_argument("the step height is outside what the walk accepts");
  }
  settings_.step_height = t_height;
}

StepSize GaitEngine::step_in_use() const noexcept {
  StepSize used{.length = std::max(settings_.step_length, asked_length_.value_or(0.0)),
                .height = settings_.step_height};
  used.length = std::max(used.length, *std::ranges::max_element(strides_));
  for (const auto& step : steps_) {
    if (step) {
      used.height = std::max(used.height, step->height);
    }
  }
  return used;
}

FootOffset GaitEngine::FootInBase(const std::size_t t_leg) const {
  const Vector2& rest = settings_.rests.at(t_leg);
  const FootOffset& foot = feet_.at(t_leg);
  return {.x = rest.x + foot.x, .y = rest.y + foot.y, .z = foot.z};
}

bool GaitEngine::AnyInTheAir() const noexcept {
  return std::ranges::any_of(steps_, [](const auto& t_step) { return t_step.has_value(); });
}

bool GaitEngine::AtRest(const std::size_t t_leg) const {
  const FootOffset& foot = feet_.at(t_leg);
  return std::hypot(foot.x, foot.y, foot.z) < kAtRest;
}

bool GaitEngine::Moving() const noexcept { return drive_.ahead != 0.0 || drive_.left != 0.0 || drive_.turn != 0.0; }

void GaitEngine::Approach(const Drive& t_wanted, const double t_most) {
  const double ahead = t_wanted.ahead - drive_.ahead;
  const double left = t_wanted.left - drive_.left;
  const double turn = t_wanted.turn - drive_.turn;
  const double way = std::hypot(ahead, left, turn);
  if (way <= t_most) {
    drive_ = t_wanted;
    return;
  }
  const double share = t_most / way;
  drive_.ahead += ahead * share;
  drive_.left += left * share;
  drive_.turn += turn * share;
}

GaitEngine::Flow GaitEngine::FlowFor(const Gait& t_gait) const {
  Flow flow;
  flow.quickest = t_gait.swing / settings_.swing_time;
  // At full speed the base goes over one step while a foot stands.
  const double top = settings_.step_length * flow.quickest / (1.0 - t_gait.swing);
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
  const double radius = settings_.step_length / 2.0 * kSlack;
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
    if (t_since.at(leg) >= kNow || steps_.at(leg) || (!Moving() && AtRest(leg))) {
      continue;
    }
    const Vector2& ground = t_flow.ground.at(leg);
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
    step.target = Vector2{.x = -ground.x * t_flow.ahead, .y = -ground.y * t_flow.ahead};
  }
  const Vector2 target = *step.target;

  const double whole = (t_swing - t_since) / t_rate;
  if (whole - t_seconds < kNow) {
    foot = {.x = target.x, .y = target.y, .z = 0.0};
    in_the_air.reset();
    strides_.at(t_leg) = settings_.step_length;
    return;
  }
  Glide(&foot.x, &step.x.speed, &step.x.acceleration, target.x, ground.x * t_slowed, whole, t_seconds);
  Glide(&foot.y, &step.y.speed, &step.y.acceleration, target.y, ground.y * t_slowed, whole, t_seconds);
  const double done = (t_since + (t_rate * t_seconds)) / t_swing;
  const double arch = std::sin(std::numbers::pi * done);
  const double settled = done * done * (3.0 - (2.0 * done));
  foot.z = (step.lifted_from * (1.0 - settled)) + (step.height * arch * arch);
}

bool GaitEngine::TakeChange() {
  current_ = selected_;
  fresh_ = true;
  if (!asked_length_) {
    return false;
  }
  // A foot that stood while the base went by the old length may be as far out as that allowed.
  std::ranges::for_each(strides_, [this](double& t_stride) { t_stride = std::max(t_stride, settings_.step_length); });
  settings_.step_length = *asked_length_;
  asked_length_.reset();
  easing_ = 1.0;
  return true;
}

void GaitEngine::EaseIn(const double t_share, const double t_cycles, const double t_seconds) {
  if (!Moving()) {
    return;
  }
  easing_ -= t_cycles;
  // A wait for a foot that the old steps left behind must not end with a jump.
  const double more = t_share + (t_seconds / settings_.swing_time);
  eased_ = more < 1.0 && (easing_ > 0.0 || eased_ < 1.0) ? more : 1.0;
}

double GaitEngine::AdvanceStretch(const double t_left) {
  // For a new length the base stops first, stepping on as when the stick is let go: a base that
  // is still moving would run into the end of the reach of its feet, and stop dead.
  const bool stopping = asked_length_ && Moving();
  if (Changing() && !stopping && !AnyInTheAir() && TakeChange()) {
    return t_left;  // the next call starts again, if anybody still wants to walk
  }
  const Gait& gait = kGaits.at(current_);
  const Flow flow = FlowFor(gait);

  if (fresh_ || !(AnyInTheAir() || Moving())) {
    phase_ = BestPhase(gait, flow);
    if (!Moving()) {
      phase_ = PhaseToSettle(gait, phase_);
    }
    fresh_ = false;
  }

  std::array<double, kLegCount> since{};
  std::ranges::transform(gait.lifts, since.begin(), [this](const double t_lift) {
    const double moment = Wrap(phase_ - t_lift);
    return moment > 1.0 - kNow ? 0.0 : moment;
  });
  if (!Changing() || stopping) {
    LiftFeet(since, flow);
  }
  if (!Moving() && !AnyInTheAir()) {  // every foot is down at rest
    walking_ = false;
    strides_.fill(settings_.step_length);
    return t_left;
  }

  double rate = flow.quickest;
  double slowed = 1.0;
  if (Moving()) {  // keep up with the feet on the ground, or make the base wait for them
    const double needed = NeededRate(since, flow);
    rate = std::min(std::max(needed, flow.usual), flow.quickest);
    slowed = std::min(needed > rate ? rate / needed : 1.0, eased_);
  }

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
  EaseIn(slowed, rate * seconds, seconds);
  phase_ = Wrap(phase_ + (rate * seconds));
  return seconds;
}

void GaitEngine::Advance(const Drive& t_wanted, const double t_seconds) {
  Drive wanted{.ahead = Limit(t_wanted.ahead), .left = Limit(t_wanted.left), .turn = Limit(t_wanted.turn)};
  if (!walking_) {
    if (wanted.ahead == 0.0 && wanted.left == 0.0 && wanted.turn == 0.0) {
      return;
    }
    walking_ = true;
    current_ = selected_;
    fresh_ = true;
    drive_ = {};
    eased_ = 1.0;
    easing_ = 0.0;
  }
  if (Changing()) {
    wanted = {};
  }
  // The pace is how fast time passes for the walk, and nothing else knows it. So the way of a foot does not depend
  // on it, not even on a change under a foot in the air.
  double left = pace_ * (std::isfinite(t_seconds) ? std::clamp(t_seconds, 0.0, kLongestAdvance) : 0.0);
  // From standing to full speed in the time of a step.
  Approach(wanted, left / settings_.swing_time);
  while (walking_ && left > kInstant) {
    left -= AdvanceStretch(left);
  }
}

}  // namespace hexapod::gait
