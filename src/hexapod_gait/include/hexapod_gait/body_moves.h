/**
 * @file body_moves.h
 * @brief Moves the body over the feet, as the joypad says.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_BODY_MOVES_H_
#define HEXAPOD_GAIT_BODY_MOVES_H_

#include <functional>
#include <optional>

#include "hexapod_gait/step_limits.h"

namespace hexapod::gait {

/** @brief How far the body is from its rest. Metres and radians, the axes of `GaitState.msg`. */
struct BodyMove {
  double up{0.0};
  double roll{0.0};  /**< Positive lifts the left side. */
  double pitch{0.0}; /**< Positive lowers the front. */
  double yaw{0.0};   /**< Positive to the left. */
};

/** @brief How much of the full speed is asked of each move, from -1 to 1. */
struct BodyDrive {
  double up{0.0};
  double roll{0.0};
  double pitch{0.0};
  double yaw{0.0};
  bool recentre{false}; /**< Back to the rest at once, whatever else is asked for. */
};

/** @brief How fast and how far the body goes. Metres, radians and seconds. */
struct BodySettings {
  double up_rate{};
  Range up; /**< Below the rest and above it, so from a negative number to a positive one. */
  double yaw_rate{};
  double yaw_most{};
  double tilt_rate{};
  double tilt_most{};
};

/**
 * @brief Works out the place of the body as the Maya panel does. No ROS.
 *
 * It follows `integrate` in `tools/maya/hexapod_link_core.py` and `Rig._write`: a move goes on for
 * as long as it is asked for and is kept when it is let go, it ends at its limit, and **one that a
 * leg cannot follow is left out whole**, the other moves of that moment with it.
 */
class BodyMoves {
 public:
  /** @brief Whether every leg reaches with the body there: anywhere in a step, or standing at rest without one. */
  using Reaches = std::function<bool(const BodyMove& t_move, const std::optional<StepSize>& t_step)>;

  /**
   * @param t_largest the longest and highest step the walk accepts
   * @throws std::invalid_argument if a speed or a limit makes no sense, or if the legs do not
   * reach that step with the body at rest
   */
  BodyMoves(const BodySettings& t_settings, Reaches t_reaches, const StepSize& t_largest);

  /**
   * @brief Move for a while.
   *
   * @param t_pace multiplies the speeds, as it does that of the steps
   * @param t_seconds since the last call; a stall counts as 0.1 s at most
   * @param t_step the step being taken, none while every foot stands at rest: the body stays where it is within reach
   */
  void Advance(const BodyDrive& t_wanted, double t_pace, double t_seconds, const std::optional<StepSize>& t_step);

  /** @brief Whether the legs reach that step with the body where it is. A walk must not begin without. */
  [[nodiscard]] bool LetsWalk(const StepSize& t_step) const { return reaches_(move_, t_step); }

  [[nodiscard]] const BodyMove& move() const noexcept { return move_; }
  /** @brief Whether the last call left a move out because of a leg. */
  [[nodiscard]] bool held() const noexcept { return held_; }

 private:
  BodySettings settings_;
  Reaches reaches_;
  BodyMove move_{};
  bool held_{false};
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_BODY_MOVES_H_
