/**
 * @file motion_gate.cc
 * @author Francesco Argentieri (francesco.argentieri89@gmail.com)
 * @brief Decides whether the robot may move at all.
 * @version 0.4.0
 * @date 2026-12-24
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#include "hexapod_bridge/motion_gate.h"

#include <stdexcept>

namespace hexapod::bridge {

MotionGate::MotionGate(const std::chrono::milliseconds t_stream_timeout, const ArmTickets& t_tickets)
    : tickets_{t_tickets}, stream_timeout_{t_stream_timeout} {
  if (t_stream_timeout <= std::chrono::milliseconds::zero()) {
    throw std::invalid_argument("the stream timeout must be greater than zero");
  }
}

MotionGate::StopCause MotionGate::NotePose(const TimePoint t_now) noexcept {
  // Judged before the new pose is recorded: a pose that ends a silence must not
  // hide it from an Update that has not run yet.
  const auto cause = Update(t_now);
  last_pose_ = t_now;
  return cause;
}

MotionGate::StopCause MotionGate::NoteServo(const bool t_ready, const TimePoint t_now) noexcept {
  last_servo_ = t_now;
  servo_ready_ = t_ready;
  return t_ready ? StopCause::kNone : Close(StopCause::kServoNotReady);
}

MotionGate::ButtonOutcome MotionGate::NoteButtons(const bool t_stop, const bool t_arm, const TimePoint t_now) noexcept {
  ButtonOutcome outcome;
  if (t_stop || stop_held_) {
    // Also for the message that lets it go: whoever armed while it was down is refused.
    tickets_.RevokeAll();
  }
  stop_held_ = t_stop;
  if (t_stop) {
    outcome.stopped = Close(StopCause::kStopButton);
  }

  outcome.arm_requested = t_arm && !arm_held_;
  arm_held_ = t_arm;
  if (outcome.arm_requested) {
    outcome.refusal = Arm(t_now);
  }
  return outcome;
}

MotionGate::Refusal MotionGate::Arm(const TimePoint t_now) noexcept {
  const auto refusal = Obstacle(t_now);
  armed_ = armed_ || refusal == Refusal::kNone;
  return refusal;
}

MotionGate::Refusal MotionGate::ArmWithTicket(const std::uint64_t t_ticket, const TimePoint t_now) noexcept {
  if (t_ticket == ArmTickets::kNone) {
    return Refusal::kNoTicket;
  }
  if (const auto obstacle = Obstacle(t_now); obstacle != Refusal::kNone) {
    return obstacle;
  }
  return tickets_.Accepts(t_ticket, t_now) ? Arm(t_now) : Refusal::kOldTicket;
}

std::uint64_t MotionGate::Ticket(const TimePoint t_now) noexcept { return tickets_.Current(t_now); }

MotionGate::Refusal MotionGate::Obstacle(const TimePoint t_now) const noexcept {
  if (stop_held_) {
    return Refusal::kStopHeld;
  }
  if (!StreamFresh(t_now)) {
    return Refusal::kNoStream;
  }
  if (ServoSilent(t_now)) {
    return Refusal::kServoSilent;
  }
  if (last_servo_.has_value() && !servo_ready_) {
    return Refusal::kServoNotReady;
  }
  return Refusal::kNone;
}

void MotionGate::Stop() noexcept {
  armed_ = false;
  // Even when it was closed: an arm may be on its way.
  tickets_.RevokeAll();
}

MotionGate::StopCause MotionGate::Update(const TimePoint t_now) noexcept {
  if (!StreamFresh(t_now)) {
    return Close(StopCause::kStreamSilent);
  }
  if (ServoSilent(t_now)) {
    return Close(StopCause::kServoSilent);
  }
  return StopCause::kNone;
}

bool MotionGate::Armed() const noexcept { return armed_; }

MotionGate::StopCause MotionGate::Close(const StopCause t_cause) noexcept {
  const auto was_armed = armed_;
  armed_ = false;
  if (was_armed) {
    tickets_.RevokeAll();
  }
  return was_armed ? t_cause : StopCause::kNone;
}

bool MotionGate::StreamFresh(const TimePoint t_now) const noexcept {
  return last_pose_.has_value() && t_now - *last_pose_ <= stream_timeout_;
}

bool MotionGate::ServoSilent(const TimePoint t_now) const noexcept {
  return last_servo_.has_value() && t_now - *last_servo_ > kServoTimeout;
}

std::string_view MotionGate::Describe(const Refusal t_refusal) noexcept {
  switch (t_refusal) {
    case Refusal::kNone:
      return "armed";
    case Refusal::kStopHeld:
      return "STOP (playstation) is held down";
    case Refusal::kNoStream:
      return "no valid pose is arriving";
    case Refusal::kServoNotReady:
      return "the servo node is not ready";
    case Refusal::kServoSilent:
      return "the servo node has gone silent";
    case Refusal::kNoTicket:
      return "the request carries no ticket";
    case Refusal::kOldTicket:
      return "the request is out of date: the robot stopped since, or it took too long. Arm again";
  }
  return "unknown reason";
}

std::string_view MotionGate::Describe(const StopCause t_cause) noexcept {
  switch (t_cause) {
    case StopCause::kNone:
      return "not stopped";
    case StopCause::kStopButton:
      return "STOP (playstation) was pressed";
    case StopCause::kStreamSilent:
      return "no valid pose arrived any more";
    case StopCause::kServoNotReady:
      return "the servo node is not ready";
    case StopCause::kServoSilent:
      return "the servo node went silent";
  }
  return "unknown cause";
}

}  // namespace hexapod::bridge
