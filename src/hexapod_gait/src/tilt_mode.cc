/**
 * @file tilt_mode.cc
 * @brief Whether the body follows the tilt of the joypad.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/tilt_mode.h"

#include <cmath>
#include <utility>

namespace hexapod::gait {

void TiltMode::Update(const TiltControls& t_controls) noexcept {
  const bool pressed = select_.Update(t_controls.select);
  const bool is_known =
      t_controls.tilt && std::isfinite(t_controls.tilt->roll) && std::isfinite(t_controls.tilt->pitch);
  if (t_controls.triangle || t_controls.playstation) {
    End("the body no longer follows the tilt of the joypad");
  } else if (!is_known) {
    End("the body no longer follows the tilt of the joypad: its motion sensor is silent");
    if (pressed) {
      news_ = "Select does nothing: there is no motion sensor of the joypad";
    }
  } else if (pressed && on()) {
    End("the body no longer follows the tilt of the joypad: Select");
  } else if (pressed || on()) {
    if (!on()) {
      news_ = "the body follows the tilt of the joypad";
    }
    tilt_ = t_controls.tilt;
  }
}

void TiltMode::NoteArmed(const bool t_armed) noexcept {
  if (std::exchange(armed_, t_armed) && !t_armed) {
    End("the body no longer follows the tilt of the joypad: the robot was stopped");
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
