/**
 * @file motion_gate.h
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

#ifndef HEXAPOD_BRIDGE_MOTION_GATE_H_
#define HEXAPOD_BRIDGE_MOTION_GATE_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "hexapod_bridge/arm_tickets.h"

namespace hexapod::bridge {

/**
 * @brief The one place that says whether poses reach the servos.
 *
 * The gate starts stopped and only a person opens it: a fresh press of `start`
 * on the joypad, or the `~/arm` service. It closes on `playstation`, on
 * `~/stop`, when no pose arrives any more, and when the servo node is not
 * ready or goes silent. Nothing opens it again by itself.
 *
 * It does not ask who sent a pose: @ref PoseSources chooses between Maya and the walk, and
 * while either is alive a change between them leaves the gate as it is.
 *
 * STOP wins over everything, for as long as it is held.
 *
 * A request to arm that crossed the network may arrive late, after a stop that was
 * pressed after it. ArmWithTicket() therefore wants a ticket, and every closure, every
 * stop asked for and every message with STOP down makes the ones issued before worthless.
 *
 * Losing the joypad does not close the gate: the rig keeps driving the robot.
 * That was decided by the owner of the robot, and it takes the STOP button away
 * with the joypad.
 *
 * Free of ROS and of ZeroMQ, and holds no clock.
 */
class MotionGate {
 public:
  /** @brief Clock the caller is expected to sample. */
  using Clock = std::chrono::steady_clock;

  /** @brief Instant handed to every method. */
  using TimePoint = Clock::time_point;

  /** @brief Silence after which a servo node seen before counts as gone. */
  static constexpr std::chrono::milliseconds kServoTimeout{300};

  /** @brief Why a request to arm was turned down. */
  enum class Refusal : std::uint8_t {
    kNone,
    kStopHeld,
    kNoStream,
    kServoNotReady,
    kServoSilent,
    kNoTicket,
    kOldTicket
  };

  /** @brief Why the gate closed. */
  enum class StopCause : std::uint8_t { kNone, kStopButton, kStreamSilent, kServoNotReady, kServoSilent };

  /** @brief What one joypad message brought about. */
  struct ButtonOutcome {
    StopCause stopped{StopCause::kNone}; /**< Set when it closed the gate. */
    bool arm_requested{false};           /**< Whether `start` was freshly pressed. */
    Refusal refusal{Refusal::kNone};     /**< Why that request was refused, if it was. */
  };

  /**
   * @brief Build a gate, stopped.
   *
   * @param t_stream_timeout silence of all poses that closes the gate
   * @param t_tickets what a request to arm over the network is checked against
   *
   * @throws std::invalid_argument if the timeout is not positive.
   */
  MotionGate(std::chrono::milliseconds t_stream_timeout, const ArmTickets& t_tickets);

  /** @brief A valid pose arrived, from either source; closes the gate if it came too late. */
  StopCause NotePose(TimePoint t_now) noexcept;

  /** @brief The servo node reported; closes the gate if it is not ready. */
  StopCause NoteServo(bool t_ready, TimePoint t_now) noexcept;

  /**
   * @brief Take in the state of the two buttons that matter.
   *
   * @param t_stop whether `playstation` is down
   * @param t_arm whether `start` is down
   * @param t_now current time
   */
  ButtonOutcome NoteButtons(bool t_stop, bool t_arm, TimePoint t_now) noexcept;

  /** @brief Open the gate, or say why not. For a person at the robot, who sees it. */
  Refusal Arm(TimePoint t_now) noexcept;

  /** @brief Open the gate for a request that crossed the network, or say why not. */
  Refusal ArmWithTicket(std::uint64_t t_ticket, TimePoint t_now) noexcept;

  /** @brief The ticket such a request has to carry from now on. */
  std::uint64_t Ticket(TimePoint t_now) noexcept;

  /** @brief Close the gate. */
  void Stop() noexcept;

  /** @brief Close the gate if anything it depends on has gone silent. */
  StopCause Update(TimePoint t_now) noexcept;

  /** @brief Whether poses may be passed on. */
  [[nodiscard]] bool Armed() const noexcept;

  /** @brief A refusal in words, for the log and the service reply. */
  [[nodiscard]] static std::string_view Describe(Refusal t_refusal) noexcept;

  /** @brief A cause in words, for the log. */
  [[nodiscard]] static std::string_view Describe(StopCause t_cause) noexcept;

 private:
  /** @brief Close the gate, reporting the cause only if it was open. */
  StopCause Close(StopCause t_cause) noexcept;

  /** @brief What keeps the gate from opening, whoever asks. */
  [[nodiscard]] Refusal Obstacle(TimePoint t_now) const noexcept;

  [[nodiscard]] bool StreamFresh(TimePoint t_now) const noexcept;
  [[nodiscard]] bool ServoSilent(TimePoint t_now) const noexcept;

  ArmTickets tickets_;
  std::optional<TimePoint> last_pose_;
  std::optional<TimePoint> last_servo_; /**< Empty until a servo node is seen. */
  std::chrono::milliseconds stream_timeout_;
  bool armed_{false};
  bool stop_held_{false};
  bool arm_held_{true}; /**< Down until seen released, so a held button cannot arm. */
  bool servo_ready_{false};
};

}  // namespace hexapod::bridge

#endif  // HEXAPOD_BRIDGE_MOTION_GATE_H_
