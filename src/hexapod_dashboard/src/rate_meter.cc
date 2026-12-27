/**
 * @file rate_meter.cc
 * @brief How many messages a second arrived lately.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_dashboard/rate_meter.h"

#include <algorithm>
#include <stdexcept>

namespace hexapod::dashboard {

RateMeter::RateMeter(const Clock::duration t_window) : window_{t_window} {
  if (t_window <= Clock::duration::zero()) {
    throw std::invalid_argument("the window of a rate must be above zero");
  }
}

void RateMeter::Mark(const Clock::time_point t_at) {
  if (!arrivals_.empty() && t_at < arrivals_.back()) {
    throw std::invalid_argument("an arrival cannot come before the one noted last");
  }
  arrivals_.push_back(t_at);
  // Nothing older than the window is ever counted again, so it is not kept.
  while (t_at - arrivals_.front() >= window_) {
    arrivals_.pop_front();
  }
}

double RateMeter::Rate(const Clock::time_point t_now) const {
  const auto counted = std::ranges::count_if(arrivals_, [this, t_now](const Clock::time_point t_arrival) {
    return t_arrival <= t_now && t_now - t_arrival < window_;
  });
  return static_cast<double>(counted) / std::chrono::duration<double>{window_}.count();
}

}  // namespace hexapod::dashboard
