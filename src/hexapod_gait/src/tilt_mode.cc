/**
 * @file tilt_mode.cc
 * @brief Whether the body follows the tilt of the joypad.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/tilt_mode.h"

#include <cmath>
#include <string_view>
#include <utility>

namespace hexapod::gait {

namespace {

std::string_view WhyNot(const BridgeSays t_says) noexcept {
  switch (t_says) {
    case BridgeSays::kSilent:
      return "Select does nothing: the bridge was not heard for 500 ms";
    case BridgeSays::kStopped:
      return "Select does nothing: the robot is not armed";
    default:
      return "Select does nothing: the robot does not follow the walk";
  }
}

}  // namespace

void TiltMode::Update(const TiltControls& t_controls) noexcept {
  const bool pressed = select_.Update(t_controls.select);
  const bool is_known =
      t_controls.tilt && std::isfinite(t_controls.tilt->roll) && std::isfinite(t_controls.tilt->pitch);
  if (t_controls.triangle || t_controls.playstation) {
    End("the body no longer follows the tilt of the joypad");
  } else if (!is_known) {
    End("the body no longer follows the tilt of the joypad: its motion sensor is silent");
    if (pressed) {
      news_ = "Select does nothing: the motion sensor of the joypad says nothing";
    }
  } else if (pressed && bridge_ != BridgeSays::kFollowsTheWalk) {
    news_ = WhyNot(bridge_);
  } else if (pressed && on()) {
    End("the body no longer follows the tilt of the joypad: Select");
  } else if (pressed || on()) {
    if (!on()) {
      news_ = "the body follows the tilt of the joypad";
    }
    tilt_ = t_controls.tilt;
  }
}

void TiltMode::NoteBridge(const BridgeSays t_says) noexcept {
  bridge_ = t_says;
  switch (bridge_) {
    case BridgeSays::kSilent:
      End("the body no longer follows the tilt of the joypad: the bridge was not heard for 500 ms");
      break;
    case BridgeSays::kStopped:
      End("the body no longer follows the tilt of the joypad: the robot was stopped");
      break;
    case BridgeSays::kFollowsAnother:
      End("the body no longer follows the tilt of the joypad: the robot does not follow the walk any more");
      break;
    case BridgeSays::kFollowsTheWalk:
      break;
  }
}

void TiltMode::Forget() noexcept {
  select_.Forget();
  End("the body no longer follows the tilt of the joypad: the joypad is silent");
}

std::string_view TiltMode::TakeNews() noexcept { return std::exchange(news_, {}); }

void TiltMode::End(const std::string_view t_why) noexcept {
  if (on()) {
    tilt_.reset();
    news_ = t_why;
  }
}

}  // namespace hexapod::gait
