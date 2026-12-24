/**
 * @file motion_limiter.h
 * @author Francesco Argentieri (francesco.argentieri89@gmail.com)
 * @brief Decides which motor moves next and how far, without ever jumping to a pose.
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

#ifndef HEXAPOD_MOTION_LIMITER_H_
#define HEXAPOD_MOTION_LIMITER_H_

#include <chrono>
#include <cstddef>
#include <optional>
#include <vector>

namespace hexapod {

/**
 * @brief Walks the joints from where they were last commanded towards a pose.
 *
 * One call to @ref Next moves at most one motor, so the caller sets the pace and
 * a stop is noticed between two motors rather than after eighteen.
 *
 * The work is planned one pass at a time. A pass takes the newest target, lets
 * the joint with the furthest to go cover what the speed limit allows in the
 * time since the previous pass, and scales the others so that all of them arrive
 * together. The counted time is capped at @ref kLongestStep: a stall, or a slow
 * pass over many motors, makes the robot slower and never makes it jump.
 *
 * Until a joint has been written once nobody knows where it is, so its first
 * command is its rest angle, sent whole. That homing keeps a pace of its own,
 * because each of those moves runs at the full speed of the servo.
 *
 * The class knows nothing of ROS or of I2C and holds no clock.
 */
class MotionLimiter {
 public:
  /** @brief Clock the caller is expected to sample. */
  using Clock = std::chrono::steady_clock;

  /** @brief Instant handed to @ref Next. */
  using TimePoint = Clock::time_point;

  /** @brief Most time one step may account for. */
  static constexpr std::chrono::milliseconds kLongestStep{100};

  /** @brief One motor to write, and the angle to write to it, in degrees. */
  struct Step {
    std::size_t joint{0}; /**< Index of the motor. */
    double angle{0.0};    /**< Angle to command, in degrees. */
  };

  /**
   * @brief Build a limiter for a set of joints whose position is unknown.
   *
   * @param t_rest rest angle of each joint, in degrees
   * @param t_max_speed speed limit, in degrees per second
   * @param t_homing_interval shortest time between two homing moves
   *
   * @throws std::invalid_argument if the speed is not positive and finite, or
   * the interval is negative.
   */
  MotionLimiter(const std::vector<double>& t_rest, double t_max_speed, std::chrono::milliseconds t_homing_interval);

  /**
   * @brief Ask for an angle; the joint gets there in as many passes as it takes.
   *
   * @throws std::out_of_range if there is no such joint.
   * @throws std::invalid_argument if the angle is not finite.
   */
  void SetTarget(std::size_t t_joint, double t_angle);

  /**
   * @brief Record an angle that was commanded by other means.
   *
   * @throws std::out_of_range if there is no such joint.
   */
  void SetCommanded(std::size_t t_joint, double t_angle);

  /** @brief The next motor to write, or nothing when none has to move. */
  [[nodiscard]] std::optional<Step> Next(TimePoint t_now);

  /** @brief Drop the pass and the target: every joint stays where it is. */
  void Hold() noexcept;

  /** @brief Whether every joint has been commanded at least once. */
  [[nodiscard]] bool Homed() const noexcept;

 private:
  struct Joint {
    double commanded{0.0}; /**< Last angle written; the rest angle until known. */
    double target{0.0};    /**< Angle asked for. */
    double goal{0.0};      /**< Angle at the end of the current pass. */
    bool known{false};     /**< Whether commanded was really written. */
  };

  /** @brief Send the next unknown joint to its rest angle, at the homing pace. */
  std::optional<Step> NextHoming(TimePoint t_now);

  /** @brief Prepare a pass; leaves the queue empty when nothing has to move. */
  void PlanPass(TimePoint t_now);

  std::vector<Joint> joints_;
  std::vector<std::size_t> pass_;        /**< Joints moving in the current pass. */
  std::size_t next_in_pass_{0};          /**< Next entry of pass_ to write. */
  std::optional<TimePoint> last_plan_;   /**< When the previous pass was planned. */
  std::optional<TimePoint> last_homing_; /**< When the previous homing move was sent. */
  std::chrono::milliseconds homing_interval_;
  double max_speed_;
};

}  // namespace hexapod

#endif  // HEXAPOD_MOTION_LIMITER_H_
