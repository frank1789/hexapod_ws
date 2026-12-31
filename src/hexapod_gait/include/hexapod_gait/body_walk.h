/**
 * @file body_walk.h
 * @brief The walk and the body over it, held together by what the legs reach.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_BODY_WALK_H_
#define HEXAPOD_GAIT_BODY_WALK_H_

#include <cstddef>
#include <optional>

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/gait_engine.h"

namespace hexapod::gait {

/**
 * @brief Puts the walking cycle and the moves of the body together. No ROS.
 *
 * As the Maya panel does, and by the choice of the owner, it looks at the pose of the moment and no further: a
 * walk is never refused because of where a foot will have to go later.
 *
 * - A move of the body that a leg cannot follow is left out, see @ref BodyMoves.
 * - **When the next step in time takes a foot where its leg does not reach, the walk freezes**: the base and
 *   every foot stay where they are, one of them perhaps in the air. It is tried again at every call, so it
 *   goes on by itself once the body or the direction lets it.
 * - Frozen, with nothing asked for any more, the body goes towards its rest until the feet can come down.
 *   At rest every leg reaches every step, so letting go always ends with the robot standing. From then until it
 *   stands the body follows no tilt, @ref BodyDrive::lean, which would take it back to where the walk froze.
 *
 * So there is a pose at every moment, and it is one the legs reach.
 */
class BodyWalk {
 public:
  BodyWalk(const GaitEngine& t_engine, BodyMoves t_body);

  /** @brief Move the body and then walk for a while, both as in their own `Advance`. */
  void Advance(const Drive& t_wanted, const BodyDrive& t_body_wanted, double t_seconds);

  /** @copydoc GaitEngine::Select */
  void Select(const std::size_t t_gait) { engine_.Select(t_gait); }
  /** @copydoc GaitEngine::SetPace */
  void SetPace(const double t_pace) { engine_.SetPace(t_pace); }
  /** @copydoc GaitEngine::SetStepLength */
  void SetStepLength(const double t_length) { engine_.SetStepLength(t_length); }
  /** @copydoc GaitEngine::SetStepHeight */
  void SetStepHeight(const double t_height) { engine_.SetStepHeight(t_height); }

  [[nodiscard]] const GaitEngine& engine() const noexcept { return engine_; }
  [[nodiscard]] const BodyMoves& body() const noexcept { return body_; }
  /** @brief The leg that does not reach the next step in time, while the walk is frozen because of it. */
  [[nodiscard]] std::optional<std::size_t> frozen_by() const noexcept { return frozen_by_; }

 private:
  GaitEngine engine_;
  BodyMoves body_;
  std::optional<std::size_t> frozen_by_;
  bool gives_way_{false}; /**< The body, for the feet to come down with everything let go. */
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_BODY_WALK_H_
