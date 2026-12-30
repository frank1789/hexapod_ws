/**
 * @file walk_reach.h
 * @brief Whether the legs reach their steps with the body somewhere else.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_WALK_REACH_H_
#define HEXAPOD_GAIT_WALK_REACH_H_

#include <array>
#include <vector>

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/gait_table.h"
#include "hexapod_gait/planar.h"
#include "hexapod_gait/step_limits.h"
#include "hexapod_model/walk_pose.h"

namespace hexapod::gait {

/**
 * @brief Asks the kinematics of `hexapod_model` about all places a foot may go to.
 *
 * Standing, those are the resting places. Walking, they are the places of the **longest and highest
 * step the walk accepts**, not of the one in use: so no change of the step, the gait or the direction
 * takes a leg out of its reach while the body is where it was let.
 */
class WalkReach {
 public:
  /**
   * @brief How far a foot goes from its rest, in halves of a step.
   *
   * It was watched in the engine at 1.02 on the ground and 1.243 in the air, where a foot swings
   * wider than it lands. `WalkReach.NoFootOfTheWalkIsOutsideThePlacesItAsksAbout` holds it.
   */
  static constexpr double kOnTheGround{1.03};
  static constexpr double kInTheAir{1.26};

  WalkReach(const std::array<Vector2, kLegCount>& t_rests, const StepLimits& t_limits, model::WalkPoseSolver t_solver);

  [[nodiscard]] bool operator()(const BodyMove& t_move, bool t_walking) const;

 private:
  model::WalkPoseSolver solver_;
  model::FootArray rests_;
  std::vector<model::FootArray> steps_;
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_WALK_REACH_H_
