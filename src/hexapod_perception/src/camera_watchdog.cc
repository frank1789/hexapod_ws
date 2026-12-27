/**
 * @file camera_watchdog.cc
 * @brief Notices a camera that streamed and then went silent.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/camera_watchdog.h"

#include <stdexcept>

namespace hexapod::perception {

StallDetector::StallDetector(const Clock::duration t_patience) : patience_{t_patience} {
  if (t_patience <= Clock::duration::zero()) {
    throw std::invalid_argument("the patience of the watchdog must be above zero");
  }
}

void StallDetector::Heard(const Clock::time_point t_now) { last_ = t_now; }

bool StallDetector::Stalled(const Clock::time_point t_now) const { return last_ && t_now - *last_ > patience_; }

}  // namespace hexapod::perception
