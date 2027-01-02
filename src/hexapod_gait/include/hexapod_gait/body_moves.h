/**
 * @file body_moves.h
 * @brief Moves the body over the feet, as the joypad says.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_BODY_MOVES_H_
#define HEXAPOD_GAIT_BODY_MOVES_H_

#include <cstddef>
#include <functional>
#include <optional>

#include "hexapod_gait/gait_engine.h"
#include "hexapod_gait/step_limits.h"

namespace hexapod::gait {

/** @brief How far the body is from its rest. Metres and radians, the axes of `GaitState.msg`. */
struct BodyMove {
  double ahead{0.0};
  double left{0.0};
  double up{0.0};
  double roll{0.0};  /**< Positive lifts the left side. */
  double pitch{0.0}; /**< Positive lowers the front. */
  double yaw{0.0};   /**< Positive to the left. */
};

/** @brief Where the body is to lean to, with the signs of @ref BodyMove. Radians. */
struct Tilt {
  double roll{0.0};
  double pitch{0.0};
};

/** @brief How much of the full speed is asked of each move, from -1 to 1. */
struct BodyDrive {
  double ahead{0.0};
  double left{0.0};
  double up{0.0};
  double roll{0.0};
  double pitch{0.0};
  double yaw{0.0};
  bool recentre{false}; /**< Back to the rest at once, whatever else is asked for. */
  /** @brief The tilt to follow, that of the joypad in the hand; the roll and the pitch above then count for nothing. */
  std::optional<Tilt> lean{};
};

/** @brief Whether nothing at all is asked for. A tilt to follow is nothing: nobody can let go of it. */
[[nodiscard]] constexpr bool IsNothing(const BodyDrive& t_drive) noexcept {
  return t_drive.ahead == 0.0 && t_drive.left == 0.0 && t_drive.up == 0.0 && t_drive.roll == 0.0 &&
         t_drive.pitch == 0.0 && t_drive.yaw == 0.0 && !t_drive.recentre;
}

/** @brief How fast and how far the body goes. Metres, radians and seconds. */
struct BodySettings {
  double shift_rate{}; /**< Ahead, back and to the sides. */
  double shift_most{};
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
 * leg cannot follow is left out whole**, the other moves of that moment with it. The feet of the moment
 * count, not where they are going.
 *
 * One thing is not the panel's: **a move towards the rest is never refused.** On the way from one place
 * within reach to the rest there may be one that is not. The body then goes past it, closer to its rest
 * in every direction, by as little as it takes.
 *
 * And **a tilt to follow**, @ref BodyDrive::lean, which `TiltMode` of the panel copies from here. The body goes there
 * at the speed of its tilts and within their limits, never at once. When there is none any more it goes back the same
 * way to the tilt it had before, unless a control of the tilt takes over from where it is. Nobody can let go of a tilt
 * as of a stick, so it holds up nothing else: the other moves are asked for first and alone, and where both tilts
 * together have no pose, one of them may.
 */
class BodyMoves {
 public:
  /**
   * @brief The first leg that does not reach its foot with the body there; none when all do.
   *
   * With the body at rest every leg has to reach every place a foot may be in: that is the way out of all others.
   */
  using LegOut = std::function<std::optional<std::size_t>(const BodyMove& t_move, const FootPlaces& t_feet)>;

  /** @throws std::invalid_argument if a speed or a limit makes no sense */
  BodyMoves(const BodySettings& t_settings, LegOut t_leg_out);

  /**
   * @brief Move for a while.
   *
   * @param t_pace multiplies the speeds, as it does that of the steps
   * @param t_seconds since the last call; a stall counts as 0.1 s at most
   * @param t_feet where they are, which the move leaves alone
   */
  void Advance(const BodyDrive& t_wanted, double t_pace, double t_seconds, const FootPlaces& t_feet);

  /** @brief Go towards the rest for a while, all moves at once and each at its own speed. As @ref Advance otherwise. */
  void Yield(double t_pace, double t_seconds, const FootPlaces& t_feet);

  /** @brief Stay as it is for this call, whatever tilt there is to follow or to go back to. */
  void Stay() noexcept { held_by_.reset(); }

  /** @brief The first leg that does not reach one of these feet with the body where it is. */
  [[nodiscard]] std::optional<std::size_t> LegOutFor(const FootPlaces& t_feet) const { return leg_out_(move_, t_feet); }

  [[nodiscard]] const BodyMove& move() const noexcept { return move_; }
  /** @brief The leg because of which the last call left a move out, if it did. */
  [[nodiscard]] std::optional<std::size_t> held_by() const noexcept { return held_by_; }

 private:
  void Take(const BodyMove& t_next, const FootPlaces& t_feet);
  /** @brief Tilt towards a place, each way by so much at most. */
  void LeanTo(const Tilt& t_goal, double t_most, const FootPlaces& t_feet);

  BodySettings settings_;
  LegOut leg_out_;
  BodyMove move_{};
  std::optional<Tilt> before_lean_; /**< Where to go back to: from the first lean until the body is there again. */
  std::optional<std::size_t> held_by_;
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_BODY_MOVES_H_
