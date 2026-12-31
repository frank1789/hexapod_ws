/**
 * @file tilt_mode.h
 * @brief Whether the body follows the tilt of the joypad.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_TILT_MODE_H_
#define HEXAPOD_GAIT_TILT_MODE_H_

#include <optional>
#include <string_view>

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/joypad_drive.h"

namespace hexapod::gait {

/** @brief What of the joypad decides about the mode. */
struct TiltControls {
  bool select{false};
  bool triangle{false};
  bool playstation{false};
  std::optional<Tilt> tilt{}; /**< How the joypad is held; none while its sensor says nothing. */
};

/**
 * @brief The switch of the mode in which the body takes the roll and the pitch of the joypad. No ROS.
 *
 * A press of Select switches it on, and off again. **It is on only while the armed robot follows the walk**, so it
 * always does what it says: Select is also a button of the Maya panel, and must not prepare anything that shows only
 * once Maya falls silent, or once somebody arms. Everything that ends it needs a new press: a stop of the robot, Maya
 * that takes over, a bridge that says nothing, Triangle, and a joypad or a sensor that falls silent. Without a tilt
 * it does not go on.
 */
class TiltMode {
 public:
  /** @brief Take a message of the joypad. */
  void Update(const TiltControls& t_controls) noexcept;

  /** @brief Take whether the robot is known to be armed. */
  void NoteArmed(bool t_armed) noexcept;

  /** @brief Take whether the robot is known to follow the poses of the walk, and not those of Maya. */
  void NoteFollowed(bool t_followed) noexcept;

  /** @brief The joypad is gone: a Select held when it is back was not pressed. */
  void Forget() noexcept;

  [[nodiscard]] bool on() const noexcept { return tilt_.has_value(); }
  /** @brief The tilt to follow, while the mode is on. */
  [[nodiscard]] const std::optional<Tilt>& tilt() const noexcept { return tilt_; }

  /** @brief What happened to the mode last, for a person; told once, then empty. */
  [[nodiscard]] std::string_view TakeNews() noexcept;

 private:
  void End(std::string_view t_why) noexcept;

  PressDetector select_;
  std::optional<Tilt> tilt_;
  bool armed_{false};
  bool followed_{false};
  std::string_view news_;
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_TILT_MODE_H_
