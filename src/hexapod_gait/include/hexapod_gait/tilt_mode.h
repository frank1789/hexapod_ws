/**
 * @file tilt_mode.h
 * @brief Whether the body follows the tilt of the joypad.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_TILT_MODE_H_
#define HEXAPOD_GAIT_TILT_MODE_H_

#include <chrono>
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

/** @brief The bridge says ten times a second what the robot does, so after this long nobody knows. The words in
 * tilt_mode.cc name it, and a test holds the two together. */
constexpr std::chrono::milliseconds kBridgeTimeout{500};

/** @brief What the robot does, as far as the tilt is concerned. */
enum class BridgeSays {
  kSilent,         /**< Not heard for @ref kBridgeTimeout, or never. The robot may be armed or not. */
  kStopped,        /**< Not armed. */
  kFollowsAnother, /**< Armed, with the poses of Maya or of nobody. */
  kFollowsTheWalk,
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

  /** @brief Take what the bridge says. */
  void NoteBridge(BridgeSays t_says) noexcept;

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
  BridgeSays bridge_{BridgeSays::kSilent};
  std::string_view news_;
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_TILT_MODE_H_
