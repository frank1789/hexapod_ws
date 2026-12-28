/**
 * @file rate_limit.cc
 * @brief Lets through so many messages a second at most.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/rate_limit.h"

#include <cmath>
#include <stdexcept>

namespace hexapod::gateway {

RateLimit::RateLimit(const double t_rate_hz) : period_{}, due_{Clock::time_point::min()} {
  if (!std::isfinite(t_rate_hz) || t_rate_hz <= 0.0) {
    throw std::invalid_argument("a rate must be above zero");
  }
  period_ = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>{1.0 / t_rate_hz});
}

bool RateLimit::Pass(const Clock::time_point t_now) {
  if (t_now < due_) {
    return false;
  }
  // From when it was due, not from now; but a pause earns nobody a burst.
  const bool on_time = due_ != Clock::time_point::min() && t_now - due_ < period_;
  due_ = (on_time ? due_ : t_now) + period_;
  return true;
}

}  // namespace hexapod::gateway
