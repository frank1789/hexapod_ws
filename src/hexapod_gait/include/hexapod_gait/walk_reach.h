/**
 * @file walk_reach.h
 * @brief Whether the legs reach their feet with the body somewhere else.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_WALK_REACH_H_
#define HEXAPOD_GAIT_WALK_REACH_H_

#include <array>
#include <cstddef>
#include <optional>

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/gait_engine.h"
#include "hexapod_gait/gait_table.h"
#include "hexapod_gait/planar.h"
#include "hexapod_gait/step_limits.h"
#include "hexapod_model/walk_pose.h"

namespace hexapod::gait {

/**
 * @brief Asks the kinematics of `hexapod_model` whether the legs reach, as @ref BodyMoves wants to know it.
 *
 * It is the question `WalkNode` asks for the same feet and the same body, so what passes here has a pose there.
 */
class WalkReach {
 public:
  /**
   * @brief How far a foot goes from its rest, in halves of the longest step.
   *
   * It was watched in the engine at 1.02 on the ground and 1.243 in the air, where a foot swings
   * wider than it lands. `WalkReach.NoFootOfTheWalkIsOutsideThePlacesItAsksAbout` holds it.
   */
  static constexpr double kOnTheGround{1.03};
  static constexpr double kInTheAir{1.26};

  /**
   * @param t_largest the longest and highest step the walk accepts
   * @throws std::invalid_argument if the legs do not reach every place of that step, in every direction, with the
   * body at rest: the way out of a frozen walk leads there
   */
  WalkReach(const std::array<Vector2, kLegCount>& t_rests, const StepSize& t_largest, model::WalkPoseSolver t_solver);

  /** @brief The first leg that does not reach its foot; none when all do. */
  [[nodiscard]] std::optional<std::size_t> operator()(const BodyMove& t_move, const FootPlaces& t_feet) const;

 private:
  /** @brief The heights asked about in the air, as shares of that of the step. */
  static constexpr std::array<double, 3> kHeights{0.1, 0.5, 1.0};

  /** @brief Whether every foot reaches every place this far from its rest and this high, the body at rest. */
  [[nodiscard]] bool HasAround(const FootPlaces& t_rests, double t_radius, double t_height) const;

  model::WalkPoseSolver solver_;
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_WALK_REACH_H_
