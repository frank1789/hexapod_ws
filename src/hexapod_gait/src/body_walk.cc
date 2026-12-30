/**
 * @file body_walk.cc
 * @brief The walk and the body over it, so that neither takes a leg out of the reach of the other.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/body_walk.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace hexapod::gait {

namespace {

bool AsksForAWalk(const Drive& t_drive) noexcept {
  return t_drive.ahead != 0.0 || t_drive.left != 0.0 || t_drive.turn != 0.0;
}

}  // namespace

BodyWalk::BodyWalk(const GaitEngine& t_engine, BodyMoves t_body) : engine_{t_engine}, body_{std::move(t_body)} {}

void BodyWalk::SetStepLength(const double t_length) {
  if (!engine_.limits().length.Holds(t_length)) {
    throw std::invalid_argument("the step length is outside what the walk accepts");
  }
  asked_length_ = t_length;
  TakeSteps();
}

void BodyWalk::SetStepHeight(const double t_height) {
  if (!engine_.limits().height.Holds(t_height)) {
    throw std::invalid_argument("the step height is outside what the walk accepts");
  }
  asked_height_ = t_height;
  TakeSteps();
}

void BodyWalk::TakeSteps() {
  // Standing too: a walk that could begin must not be refused because of a step asked for since.
  if (asked_length_) {
    const StepSize used = engine_.step_in_use();
    if (*asked_length_ <= used.length || body_.LetsWalk({.length = *asked_length_, .height = used.height})) {
      engine_.SetStepLength(*asked_length_);
      asked_length_.reset();
    }
  }
  if (asked_height_) {
    const StepSize used = engine_.step_in_use();
    if (*asked_height_ <= used.height || body_.LetsWalk({.length = used.length, .height = *asked_height_})) {
      engine_.SetStepHeight(*asked_height_);
      asked_height_.reset();
    }
  }
}

void BodyWalk::Advance(const Drive& t_wanted, const BodyDrive& t_body_wanted, const double t_seconds) {
  TakeSteps();
  walk_waits_ = !engine_.walking() && AsksForAWalk(t_wanted) && !body_.LetsWalk(engine_.step_in_use());
  engine_.Advance(walk_waits_ ? Drive{} : t_wanted, t_seconds);
  body_.Advance(t_body_wanted, engine_.pace(), t_seconds,
                engine_.walking() ? std::optional{engine_.step_in_use()} : std::nullopt);
}

}  // namespace hexapod::gait
