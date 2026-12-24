/**
 * @file motion_limiter.cc
 * @author Francesco Argentieri (francesco.argentieri89@gmail.com)
 * @brief Decides which motor moves next and how far, without ever jumping to a pose.
 * @version 0.4.0
 * @date 2026-12-24
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "motion_limiter.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace hexapod {

MotionLimiter::MotionLimiter(const std::vector<double>& t_rest, const double t_max_speed,
                             const std::chrono::milliseconds t_homing_interval)
    : homing_interval_{t_homing_interval}, max_speed_{t_max_speed} {
  if (!std::isfinite(t_max_speed) || t_max_speed <= 0.0) {
    throw std::invalid_argument("the joint speed limit must be a positive number of degrees per second");
  }
  if (t_homing_interval < std::chrono::milliseconds::zero()) {
    throw std::invalid_argument("the homing interval cannot be negative");
  }

  joints_.reserve(t_rest.size());
  pass_.reserve(t_rest.size());
  for (const auto rest : t_rest) {
    joints_.push_back({.commanded = rest, .target = rest, .goal = rest, .known = false});
  }
}

void MotionLimiter::SetTarget(const std::size_t t_joint, const double t_angle) {
  if (!std::isfinite(t_angle)) {
    throw std::invalid_argument("a joint target must be a finite angle");
  }
  joints_.at(t_joint).target = t_angle;
}

void MotionLimiter::SetCommanded(const std::size_t t_joint, const double t_angle) {
  joints_.at(t_joint) = {.commanded = t_angle, .target = t_angle, .goal = t_angle, .known = true};
}

std::optional<MotionLimiter::Step> MotionLimiter::Next(const TimePoint t_now) {
  if (!Homed()) {
    return NextHoming(t_now);
  }

  if (next_in_pass_ >= pass_.size()) {
    PlanPass(t_now);
    if (pass_.empty()) {
      return std::nullopt;
    }
  }

  const auto index = pass_.at(next_in_pass_++);
  auto& joint = joints_.at(index);
  joint.commanded = joint.goal;
  return Step{.joint = index, .angle = joint.commanded};
}

std::optional<MotionLimiter::Step> MotionLimiter::NextHoming(const TimePoint t_now) {
  if (last_homing_.has_value() && t_now - *last_homing_ < homing_interval_) {
    return std::nullopt;
  }

  const auto unknown = std::ranges::find_if(joints_, [](const Joint& joint) { return !joint.known; });
  unknown->known = true;
  last_homing_ = t_now;
  last_plan_ = t_now;
  return Step{.joint = static_cast<std::size_t>(std::distance(joints_.begin(), unknown)), .angle = unknown->commanded};
}

void MotionLimiter::PlanPass(const TimePoint t_now) {
  pass_.clear();
  next_in_pass_ = 0;

  // Right after a hold there is no previous pass to count from: this call only
  // starts the clock.
  const auto elapsed =
      std::clamp<Clock::duration>(t_now - last_plan_.value_or(t_now), Clock::duration::zero(), kLongestStep);
  last_plan_ = t_now;

  double furthest = 0.0;
  for (const auto& joint : joints_) {
    furthest = std::max(furthest, std::abs(joint.target - joint.commanded));
  }

  const auto reach = max_speed_ * std::chrono::duration<double>{elapsed}.count();
  if (furthest <= 0.0 || reach <= 0.0) {
    return;
  }

  // The last pass lands on the target itself, not on a rounded sum of steps.
  const auto arrives = reach >= furthest;
  const auto share = reach / furthest;
  for (std::size_t index = 0; index < joints_.size(); ++index) {
    auto& joint = joints_[index];
    const auto distance = joint.target - joint.commanded;
    if (std::abs(distance) > 0.0) {
      joint.goal = arrives ? joint.target : joint.commanded + (distance * share);
      pass_.push_back(index);
    }
  }
}

void MotionLimiter::Hold() noexcept {
  pass_.clear();
  next_in_pass_ = 0;
  last_plan_.reset();
  for (auto& joint : joints_) {
    joint.target = joint.commanded;
    joint.goal = joint.commanded;
  }
}

bool MotionLimiter::Homed() const noexcept {
  return std::ranges::all_of(joints_, [](const Joint& joint) { return joint.known; });
}

}  // namespace hexapod
