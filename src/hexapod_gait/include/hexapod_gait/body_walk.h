/**
 * @file body_walk.h
 * @brief The walk and the body over it, so that neither takes a leg out of the reach of the other.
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
 * The step that is being taken limits the body, and the body limits the next step:
 *
 * - walking, the body stays where every place of the step in use is within reach;
 * - a walk does not begin while the body is further out, and begins by itself once it is back, if the
 *   direction is still held;
 * - a longer or a higher step waits until the body is back where the legs reach it, and the walk goes
 *   on with the old one. A smaller one never waits.
 */
class BodyWalk {
 public:
  BodyWalk(const GaitEngine& t_engine, BodyMoves t_body);

  /** @brief Walk and move the body for a while, both as in their own `Advance`. */
  void Advance(const Drive& t_wanted, const BodyDrive& t_body_wanted, double t_seconds);

  /** @copydoc GaitEngine::Select */
  void Select(const std::size_t t_gait) { engine_.Select(t_gait); }
  /** @copydoc GaitEngine::SetPace */
  void SetPace(const double t_pace) { engine_.SetPace(t_pace); }

  /**
   * @brief Ask for another length, taken as in @ref GaitEngine once the body allows it. The last one counts.
   *
   * @throws std::invalid_argument outside the limits; what was asked for before still counts
   */
  void SetStepLength(double t_length);

  /** @brief As @ref SetStepLength, for the height. */
  void SetStepHeight(double t_height);

  [[nodiscard]] const GaitEngine& engine() const noexcept { return engine_; }
  [[nodiscard]] const BodyMoves& body() const noexcept { return body_; }
  /** @brief Whether a walk is asked for and does not begin, because of where the body is. */
  [[nodiscard]] bool walk_waits() const noexcept { return walk_waits_; }
  /** @brief Whether a longer or a higher step was asked for that the body does not allow yet. */
  [[nodiscard]] bool step_waits() const noexcept { return asked_length_ || asked_height_; }

 private:
  void TakeSteps();

  GaitEngine engine_;
  BodyMoves body_;
  std::optional<double> asked_length_;
  std::optional<double> asked_height_;
  bool walk_waits_{false};
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_BODY_WALK_H_
