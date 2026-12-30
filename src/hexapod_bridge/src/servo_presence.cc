/**
 * @file servo_presence.cc
 * @brief Whether this robot has a servo node.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_bridge/servo_presence.h"

namespace hexapod::bridge {

std::string_view NameOf(const Servos t_servos) noexcept {
  switch (t_servos) {
    case Servos::kUnknown:
      return "unknown";
    case Servos::kAbsent:
      return "absent";
    case Servos::kPresent:
      return "present";
  }
  return "unknown";
}

ServoPresence::ServoPresence(const bool t_started_without, const TimePoint t_now) noexcept
    : since_{t_now}, started_without_{t_started_without} {}

void ServoPresence::NoteSeen() noexcept { seen_ = true; }

Servos ServoPresence::Now(const TimePoint t_now) const noexcept {
  if (seen_) {
    return Servos::kPresent;
  }
  return started_without_ && t_now - since_ >= kWatch ? Servos::kAbsent : Servos::kUnknown;
}

}  // namespace hexapod::bridge
