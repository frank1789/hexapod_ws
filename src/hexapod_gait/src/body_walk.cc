/**
 * @file body_walk.cc
 * @brief The walk and the body over it, held together by what the legs reach.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/body_walk.h"

#include <utility>

namespace hexapod::gait {

BodyWalk::BodyWalk(const GaitEngine& t_engine, BodyMoves t_body) : engine_{t_engine}, body_{std::move(t_body)} {}

void BodyWalk::Advance(const Drive& t_wanted, const BodyDrive& t_body_wanted, const double t_seconds) {
  const bool is_let_go = IsNothing(t_wanted) && !engine_.moving() && IsNothing(t_body_wanted);
  gives_way_ = gives_way_ && is_let_go && engine_.walking();
  if (gives_way_) {
    body_.Stay();
  } else {
    body_.Advance(t_body_wanted, engine_.pace(), t_seconds, engine_.FeetInBase());
  }

  GaitEngine next = engine_;
  next.Advance(t_wanted, t_seconds);
  frozen_by_ = body_.LegOutFor(next.FeetInBase());
  if (!frozen_by_) {
    engine_ = next;
    return;
  }
  // The direction has to follow the stick: one the walk still had from before would keep it here.
  engine_.Hold(t_wanted, t_seconds);
  if (IsNothing(t_wanted) && !engine_.moving() && IsNothing(t_body_wanted)) {
    gives_way_ = true;
    body_.Yield(engine_.pace(), t_seconds, engine_.FeetInBase());
  }
}

}  // namespace hexapod::gait
