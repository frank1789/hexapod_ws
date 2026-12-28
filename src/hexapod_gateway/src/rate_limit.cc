/**
 * @file rate_limit.cc
 * @brief Lets through so many messages a second at most.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/rate_limit.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace hexapod::gateway {

namespace {

double Checked(const double t_rate_hz) {
  if (!std::isfinite(t_rate_hz) || t_rate_hz <= 0.0) {
    throw std::invalid_argument("a rate must be above zero");
  }
  return t_rate_hz;
}

}  // namespace

RateLimit::RateLimit(const double t_rate_hz) : period_{}, due_{Clock::time_point::min()} {
  period_ = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>{1.0 / Checked(t_rate_hz)});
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

Allowance::Allowance(const double t_rate_hz)
    : rate_hz_{Checked(t_rate_hz)}, most_{std::max(1.0, rate_hz_)}, left_{most_} {}

bool Allowance::Take(const Clock::time_point t_now) {
  const std::chrono::duration<double> since = t_now - filled_at_;
  left_ = std::min(most_, left_ + (rate_hz_ * std::max(0.0, since.count())));
  filled_at_ = t_now;
  if (left_ < 1.0) {
    return false;
  }
  left_ -= 1.0;
  return true;
}

}  // namespace hexapod::gateway
