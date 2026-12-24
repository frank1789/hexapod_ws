/**
 * @file write_interval.h
 * @author Francesco Argentieri (francesco.argentieri89@gmail.com)
 * @brief Chooses the time between two motor writes, within what the robot allows.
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

#ifndef HEXAPOD_WRITE_INTERVAL_H_
#define HEXAPOD_WRITE_INTERVAL_H_

#include <chrono>
#include <cstdint>

namespace hexapod {

/**
 * @brief The update interval of the robot, and how far a sender may change it.
 *
 * A shorter interval starts more servos close together and raises the current
 * peak, and the request comes from an unauthenticated port. The robot therefore
 * keeps a floor of its own, and a request below it is raised to it.
 */
class WriteInterval {
 public:
  /** @brief Longest interval that makes sense: one motor a second. */
  static constexpr std::chrono::milliseconds kLongest{1000};

  /**
   * @brief Describe what the robot allows.
   *
   * @param t_configured interval used when nobody asks for another
   * @param t_floor shortest interval a sender may ask for; zero means the
   * configured one, so that a sender can only slow the robot down
   *
   * @throws std::invalid_argument if the configured interval is outside 1 ms to
   * @ref kLongest, or the floor is negative or above it.
   */
  WriteInterval(std::chrono::milliseconds t_configured, std::chrono::milliseconds t_floor);

  /**
   * @brief The interval to use for a request, in milliseconds.
   *
   * @param t_requested_ms what was asked for; zero means nothing was
   */
  [[nodiscard]] std::chrono::milliseconds Select(std::uint32_t t_requested_ms) const noexcept;

  /** @brief Shortest interval a sender may obtain. */
  [[nodiscard]] std::chrono::milliseconds Floor() const noexcept;

 private:
  std::chrono::milliseconds configured_;
  std::chrono::milliseconds floor_;
};

}  // namespace hexapod

#endif  // HEXAPOD_WRITE_INTERVAL_H_
