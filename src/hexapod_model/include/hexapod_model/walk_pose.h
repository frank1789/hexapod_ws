/**
 * @file walk_pose.h
 * @brief From the feet of the walk to the angles of the eighteen servos.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_MODEL_WALK_POSE_H_
#define HEXAPOD_MODEL_WALK_POSE_H_

#include <array>
#include <cstddef>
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
  /** @brief The first leg without a solution, in the order of `LegIndex`; none when it is the body that is no number.
   */
  std::optional<std::size_t> leg;
};

/** @brief How far the body is from its rest, as `gait/state` says it. Metres and radians. */
struct BodyMove {
  double ahead{0.0};
  double left{0.0};
  double up{0.0};
  double roll{0.0};  /**< About x, ahead: positive lifts the left side. */
  double pitch{0.0}; /**< About y, to the left: positive lowers the front. */
  double yaw{0.0};   /**< About z: positive to the left. */
};

/**
 * @brief Solves the six legs for the feet and the body of `gait/state`.
 *
 * At rest the body is level, its hips as high above the ground as when every
 * joint of the model is at 0. The base of the walk is that body, x ahead. A move
 * of the body leaves the feet where they are.
 *
 * A pose is whole or absent: nothing is clamped, and no leg is left out.
 */
class WalkPoseSolver {
 public:
  /**
   * @param t_pivot height above the hips of the point the body turns about, metres
   * @throws std::invalid_argument if a leg of the model cannot be solved, or the pivot is not finite
   */
  WalkPoseSolver(const HexapodModel& t_model, const JointConvention& t_convention, double t_pivot);

  /**
   * @param t_feet seen from the base, z above the ground, in the order of `LegIndex`; metres
   * @param t_move of the body from its rest
   */
  [[nodiscard]] WalkPose Solve(const FootArray& t_feet, const BodyMove& t_move = {}) const;

  /** @brief Where a move takes the body, seen from the base on the ground. */
  [[nodiscard]] BodyPose Moved(const BodyMove& t_move) const;

  /** @brief How high the hips are above the ground at rest, metres. */
  [[nodiscard]] double hip_height() const noexcept { return body_.position().z(); }

 private:
  HexapodModel model_;
  JointConvention convention_;
  BodyPose body_; /**< At rest. */
  double pivot_;
};

}  // namespace hexapod::model

#endif  // HEXAPOD_MODEL_WALK_POSE_H_
