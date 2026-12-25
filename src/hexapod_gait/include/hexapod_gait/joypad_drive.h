/**
 * @file joypad_drive.h
 * @brief What the joypad asks of the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_JOYPAD_DRIVE_H_
#define HEXAPOD_GAIT_JOYPAD_DRIVE_H_

#include "hexapod_gait/gait_engine.h"

namespace hexapod::gait {

/** @brief The controls that walk the robot. */
struct WalkControls {
  double left_x{0.0}; /**< L3, positive to the right. */
  double left_y{0.0}; /**< L3, positive away from the person. */
  bool square{false};
  bool circle{false};
};

/**
 * @brief Turns the joypad into a direction.
 *
 * L3 forward and back walks, L3 to the side turns, Square walks to the left
 * and Circle to the right.
 */
class JoypadDrive {
 public:
  /**
   * @param t_dead_zone how far L3 may lean and still count as centred
   * @param t_curve 1 grows evenly past the dead zone; higher values stay close
   * to zero for longer, for fine movements
   * @throws std::invalid_argument if the dead zone is not in [0, 1) or the
   * curve is not in [1, 5]
   */
  JoypadDrive(double t_dead_zone, double t_curve);

  [[nodiscard]] Drive Read(const WalkControls& t_controls) const noexcept;

 private:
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

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_JOYPAD_DRIVE_H_
