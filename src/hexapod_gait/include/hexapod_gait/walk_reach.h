/**
 * @file walk_reach.h
 * @brief Whether the legs reach their steps with the body somewhere else.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_WALK_REACH_H_
#define HEXAPOD_GAIT_WALK_REACH_H_

#include <array>
#include <optional>

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/gait_table.h"
#include "hexapod_gait/planar.h"
#include "hexapod_gait/step_limits.h"
#include "hexapod_model/walk_pose.h"

namespace hexapod::gait {

/**
 * @brief Asks the kinematics of `hexapod_model` about all places a foot may go to.
 *
 * Standing, those are the resting places. Walking, they are the places of one step in **every direction and
 * every gait**: a stick is thrown and L3 pressed faster than a foot lands, so neither may take a leg
 * out of its reach. The step itself changes only as @ref BodyWalk lets it.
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

  WalkReach(const std::array<Vector2, kLegCount>& t_rests, model::WalkPoseSolver t_solver);

  [[nodiscard]] bool operator()(const BodyMove& t_move, const std::optional<StepSize>& t_step) const;

 private:
  /** @brief The heights asked about in the air, as shares of that of the step. */
  static constexpr std::array<double, 3> kHeights{0.1, 0.5, 1.0};

  [[nodiscard]] bool Has(const model::FootArray& t_feet, const model::BodyMove& t_move) const;
  /** @brief Whether every foot reaches every place this far from its rest and this high. */
  [[nodiscard]] bool HasAround(double t_radius, double t_height, const model::BodyMove& t_move) const;

  model::WalkPoseSolver solver_;
  model::FootArray rests_;
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_WALK_REACH_H_
