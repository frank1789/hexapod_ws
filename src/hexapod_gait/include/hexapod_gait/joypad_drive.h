/**
 * @file joypad_drive.h
 * @brief What the joypad asks of the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_JOYPAD_DRIVE_H_
#define HEXAPOD_GAIT_JOYPAD_DRIVE_H_

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/gait_engine.h"

namespace hexapod::gait {

/** @brief The controls that walk the robot. */
struct WalkControls {
  double left_x{0.0}; /**< L3, positive to the right. */
  double left_y{0.0}; /**< L3, positive away from the person. */
  bool square{false};
  bool circle{false};
};

/** @brief The controls that move the body over the feet. */
struct BodyControls {
  double right_x{0.0}; /**< R3 as `joypad/state` says it, positive to the right. */
  double right_y{0.0};
  double l2{0.0}; /**< The triggers, from 0 to 1. */
  double r2{0.0};
  bool l1{false};
  bool r1{false};
  bool arrow_up{false};
  bool arrow_down{false};
  bool arrow_left{false};
  bool arrow_right{false};
  bool triangle{false};
};

/**
 * @brief Turns the joypad into a direction of the walk, and into moves of the body.
 *
 * L3 forward and back walks, L3 to the side turns, Square walks to the left
 * and Circle to the right.
 *
 * R2 raises the body and L2 lowers it, L1 twists it to the left and R1 to the right, R3 tilts
 * it, the arrows push it ahead, back and to the sides, Triangle recentres it. These are the lines of `Body_01_ctrl` in
 * `tools/maya/link_config.json`, in the axes of the walk: its x is the X of the rig, its y is -Z
 * and its z is Y. So rotateX is the roll, rotateY the yaw and rotateZ **the pitch the other way round**.
 *
 * Select recentres nothing, here or in the panel: it is the switch of @ref TiltMode, by the decision of the owner of
 * 30 December 2026.
 */
class JoypadDrive {
 public:
  /**
   * @param t_dead_zone how far a stick may lean and still count as centred
   * @param t_curve 1 grows evenly past the dead zone; higher values stay close
   * to zero for longer, for fine movements
   * @throws std::invalid_argument if the dead zone is not in [0, 1) or the
   * curve is not in [1, 5]
   */
  JoypadDrive(double t_dead_zone, double t_curve);

  [[nodiscard]] Drive Read(const WalkControls& t_controls) const noexcept;
  [[nodiscard]] BodyDrive ReadBody(const BodyControls& t_controls) const noexcept;

 private:
  /** @brief A stick past its dead zone and along its curve, or nothing. */
  [[nodiscard]] Vector2 Shape(double t_x, double t_y) const noexcept;

  double dead_zone_;
  double curve_;
};

/** @brief Tells a press from a button that is being held. */
class PressDetector {
 public:
  /** @brief Whether the button went down since the last call. */
  bool Update(const bool t_down) noexcept {
    const bool pressed = known_ && t_down && !down_;
    known_ = true;
    down_ = t_down;
    return pressed;
  }

  /** @brief Forget the button: if it is down next time, it was not seen going down. */
  void Forget() noexcept { known_ = false; }

 private:
  bool known_{false};
  bool down_{false};
};

/**
 * @brief Triangle: back to the rest pose of the walk.
 *
 * From a press on, the walk is asked for nothing, so it ends as when the stick
 * is let go. The controls count again once, at the same moment, every foot is at
 * rest and they are released: a stick held through it does not walk away.
 */
class RestReturn {
 public:
  /** @brief Take Triangle from a joypad message. */
  void Update(const bool t_triangle) noexcept {
    if (triangle_.Update(t_triangle)) {
      returning_ = true;
    }
  }

  /**
   * @brief What the walk is to be asked for.
   *
   * @param t_wanted what the controls ask for
   * @param t_heard whether the joypad is being heard: silence releases nothing
   * @param t_walking whether a foot is still away from its rest
   */
  [[nodiscard]] Drive Apply(const Drive& t_wanted, bool t_heard, bool t_walking) noexcept;

  /** @brief The joypad is gone: Triangle held when it is back was not pressed. */
  void Forget() noexcept { triangle_.Forget(); }

 private:
  PressDetector triangle_;
  bool returning_{false};
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_JOYPAD_DRIVE_H_
