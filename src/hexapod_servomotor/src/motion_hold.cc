/**
 * @file motion_hold.cc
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

#include "motion_hold.h"

namespace hexapod {

MotionHold::MotionHold(const std::chrono::milliseconds t_timeout) noexcept : timeout_{t_timeout} {}

void MotionHold::NoteGate(const bool t_enabled, const TimePoint t_now) noexcept {
  if (!Fresh(t_now)) {
    acknowledged_ = false;
  }
  if (!t_enabled) {
    acknowledged_ = true;
  }
  enabled_ = t_enabled;
  last_message_ = t_now;
}

bool MotionHold::MayMove(const TimePoint t_now) const noexcept { return enabled_ && Ready(t_now); }

bool MotionHold::Ready(const TimePoint t_now) const noexcept { return acknowledged_ && Fresh(t_now); }

bool MotionHold::Fresh(const TimePoint t_now) const noexcept {
  return last_message_.has_value() && t_now - *last_message_ <= timeout_;
}

}  // namespace hexapod
