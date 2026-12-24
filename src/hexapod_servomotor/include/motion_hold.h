/**
 * @file motion_hold.h
 * @author Francesco Argentieri (francesco.argentieri89@gmail.com)
 * @brief Keeps the servos still unless somebody is clearly allowing them to move.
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

#ifndef HEXAPOD_MOTION_HOLD_H_
#define HEXAPOD_MOTION_HOLD_H_

#include <chrono>
#include <optional>

namespace hexapod {

/**
 * @brief Turns the stream of `motion_enabled` messages into "move" or "hold".
 *
 * A message that says stop, and equally a stream that goes silent, holds. The
 * hold latches: after a silence, and after any start of the node, a message that
 * says move counts only once one that says stop has been seen. Otherwise a fault
 * that clears would set the robot moving with nobody asking for it.
 *
 * Free of ROS, and holds no clock.
 */
class MotionHold {
 public:
  /** @brief Clock the caller is expected to sample. */
  using Clock = std::chrono::steady_clock;

  /** @brief Instant handed to every method. */
  using TimePoint = Clock::time_point;

  /**
   * @brief Build a hold.
   *
   * @param t_timeout silence after which the gate counts as gone
   */
  explicit MotionHold(std::chrono::milliseconds t_timeout) noexcept;

  /** @brief Take in one `motion_enabled` message. */
  void NoteGate(bool t_enabled, TimePoint t_now) noexcept;

  /** @brief Whether a motor may be written now. */
  [[nodiscard]] bool MayMove(TimePoint t_now) const noexcept;

  /** @brief Whether the next message that says move would be obeyed. */
  [[nodiscard]] bool Ready(TimePoint t_now) const noexcept;

 private:
  /** @brief Whether the last message is recent enough to count. */
  [[nodiscard]] bool Fresh(TimePoint t_now) const noexcept;

  std::optional<TimePoint> last_message_;
  std::chrono::milliseconds timeout_;
  bool enabled_{false};
  bool acknowledged_{false}; /**< Whether a stop was seen since the last silence. */
};

}  // namespace hexapod

#endif  // HEXAPOD_MOTION_HOLD_H_
