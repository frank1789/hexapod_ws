/**
 * @file walk_pose.h
 * @brief From the feet of the walk to the angles of the eighteen servos.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_MODEL_WALK_POSE_H_
#define HEXAPOD_MODEL_WALK_POSE_H_

#include <array>
#include <optional>
#include <string>

#include "hexapod_model/joint_map.h"
#include "model.h"

namespace hexapod::model {

/** @brief What came of the feet: angles, or why there are none. */
struct WalkPose {
  /** @brief As `joint_command` counts them, in the order of `kModelJoints`. Absent unless all six legs reach. */
  std::optional<std::array<double, kJointCount>> radians;
  std::string problem; /**< In words, naming the leg; empty with a solution. */
};

/**
 * @brief Solves the six legs for the feet of `gait/state`.
 *
 * The body is level, its hips as high above the ground as at rest, when every
 * joint of the model is at 0. The base of the walk is the body, x ahead.
 *
 * A pose is whole or absent: nothing is clamped, and no leg is left out.
 */
class WalkPoseSolver {
 public:
  /** @throws std::invalid_argument if a leg of the model cannot be solved. */
  WalkPoseSolver(const HexapodModel& t_model, const JointConvention& t_convention);

  /** @param t_feet seen from the base, z above the ground, in the order of `LegIndex`; metres */
  [[nodiscard]] WalkPose Solve(const FootArray& t_feet) const;

  /** @brief How high the hips are above the ground, metres. */
  [[nodiscard]] double hip_height() const noexcept { return body_.position().z(); }

 private:
  HexapodModel model_;
  JointConvention convention_;
  BodyPose body_;
};

}  // namespace hexapod::model

#endif  // HEXAPOD_MODEL_WALK_POSE_H_
