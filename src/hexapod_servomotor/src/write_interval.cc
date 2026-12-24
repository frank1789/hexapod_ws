/**
 * @file write_interval.cc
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

#include "write_interval.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace hexapod {

using std::chrono::milliseconds;

WriteInterval::WriteInterval(const milliseconds t_configured, const milliseconds t_floor)
    : configured_{t_configured}, floor_{t_floor == milliseconds::zero() ? t_configured : t_floor} {
  if (t_configured < milliseconds{1} || t_configured > kLongest) {
    throw std::invalid_argument("stream_write_interval_ms must be between 1 and " + std::to_string(kLongest.count()));
  }
  if (t_floor < milliseconds::zero() || t_floor > t_configured) {
    throw std::invalid_argument("min_write_interval_ms must be between 0 and stream_write_interval_ms (" +
                                std::to_string(t_configured.count()) + ")");
  }
}

milliseconds WriteInterval::Select(const std::uint32_t t_requested_ms) const noexcept {
  if (t_requested_ms == 0) {
    return configured_;
  }
  return std::clamp(milliseconds{t_requested_ms}, floor_, kLongest);
}

milliseconds WriteInterval::Floor() const noexcept { return floor_; }

}  // namespace hexapod
